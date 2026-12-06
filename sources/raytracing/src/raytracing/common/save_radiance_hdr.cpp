#include "raytracing/common/save_radiance_hdr.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <logging.h>
#include <vector>

static const auto Log = logging::scope("RadianceHDR");

namespace raytracer
{
    namespace
    {
        using Byte = std::uint8_t;
        using RGBE = std::array<Byte, 4>;

        constexpr ASizeT RGBEBytes = 4;

        // the widths Radiance run-length encodes; shorter and longer scanlines are flat
        constexpr ASizeT MinEncodedWidth = 8;
        constexpr ASizeT MaxEncodedWidth = 0x7fff;

        // a run of at least MinRun equal bytes gets a run code (128 + count, up to 127 bytes), the bytes between runs
        // literal codes (count, up to 128 bytes)
        constexpr ASizeT MinRun = 4;
        constexpr ASizeT MaxRun = 127;
        constexpr ASizeT MaxLiteral = 128;
        constexpr ASizeT RunFlag = 128;

        constexpr int ExponentBias = 128;
        constexpr int MantissaBits = 8;

        // pixels whose largest channel lies at or below this are black: Radiance's limit, which also keeps the
        // mantissas' scale 2^(8 - e) a normal float
        const auto BlackLimit = static_cast<Float>(1e-32);

        // the largest value of the format: mantissa 255 at the exponent byte 255, 255 / 256 * 2^127
        const auto LargestValue = Float4(std::ldexp(static_cast<Float>(255), ExponentBias - 1 - MantissaBits));

        // The RGBE bytes of a texel's x, y and z: the largest channel m 2^e (m in [0.5, 1)) gives the exponent, each
        // channel's mantissa is its value times 2^(8 - e), truncated (Radiance's rounding)
        [[nodiscard]] RGBE encodePixel(const Float4& texel) noexcept
        {
            // negative channels and NaN (whose comparisons fail) as 0, values beyond the format's range at its largest
            const Float4 channels = min(select(texel > Zero<Float4>(), texel, Zero<Float4>()), LargestValue);
            const Float largest = max3(channels);
            if (largest <= BlackLimit)
            {
                return {};
            }
            const auto exponent = std::ilogb(largest) + One<int>();
            // the largest mantissa lies in [128, 256): the scale is a power of two, the product exact
            const Float4 scaled = floor(channels * Float4(std::ldexp(One<Float>(), MantissaBits - exponent)));
            const Int4 mantissas = convert<Int4>(scaled);
            return {
                static_cast<Byte>(x(mantissas)), static_cast<Byte>(y(mantissas)), static_cast<Byte>(z(mantissas)),
                static_cast<Byte>(exponent + ExponentBias)
            };
        }

        // The length of the run of equal bytes of a component from index on, at most limit
        [[nodiscard]] ASizeT runLength(const Byte* const component, const ASizeT index, const ASizeT width,
                                       const ASizeT limit) noexcept
        {
            const auto value = component[index * RGBEBytes];
            auto length = One<ASizeT>();
            while (index + length < width && length < limit && component[(index + length) * RGBEBytes] == value)
            {
                ++length;
            }
            return length;
        }

        // Appends one component of a scanline's pixels (every fourth byte from component on), run-length encoded
        void encodeComponent(const Byte* const component, const ASizeT width, std::vector<Byte>& encoded)
        {
            auto index = Zero<ASizeT>();
            while (index < width)
            {
                if (const auto run = runLength(component, index, width, MaxRun); run >= MinRun)
                {
                    encoded.push_back(static_cast<Byte>(RunFlag + run));
                    encoded.push_back(component[index * RGBEBytes]);
                    index += run;
                    continue;
                }

                // a literal up to the next run worth its code
                const auto start = index;
                do
                {
                    ++index;
                } while (index < width && index - start < MaxLiteral
                         && runLength(component, index, width, MinRun) < MinRun);
                encoded.push_back(static_cast<Byte>(index - start));
                for (auto i = start; i < index; ++i)
                {
                    encoded.push_back(component[i * RGBEBytes]);
                }
            }
        }
    }

    bool saveRadianceHDR(const HDRImage& image, const std::string& filename)
    {
        std::ofstream file(filename.c_str(), std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return false;
        }

        const auto resolution = image.getResolution();
        const auto width = x(resolution);
        const auto height = y(resolution);
        file << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " << height << " +X " << width << '\n';

        const auto encodedScanlines = width >= MinEncodedWidth && width <= MaxEncodedWidth;
        std::vector<Byte> scanline(width * RGBEBytes);
        std::vector<Byte> encoded;
        encoded.reserve(width * (RGBEBytes + One<ASizeT>()) + RGBEBytes);
        // the file's top row first, the image's bottom row first
        for (auto line = Zero<ASizeT>(); line < height; ++line)
        {
            const auto* const texels = image.getData() + (height - One<ASizeT>() - line) * width;
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto pixel = encodePixel(texels[column]);
                std::ranges::copy(pixel, scanline.begin() + static_cast<std::ptrdiff_t>(column * RGBEBytes));
            }

            const auto* bytes = &scanline;
            if (encodedScanlines)
            {
                // the marker of a run-length encoded scanline (no pixel starts so: its largest mantissa has the high
                // bit), its width, then the components one after the other
                encoded = {2, 2, static_cast<Byte>(width >> 8), static_cast<Byte>(width & 0xff)};
                for (auto component = Zero<ASizeT>(); component < RGBEBytes; ++component)
                {
                    encodeComponent(scanline.data() + component, width, encoded);
                }
                bytes = &encoded;
            }
            file.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
        }

        file.flush();
        file.close();
        return file.good();
    }
}
