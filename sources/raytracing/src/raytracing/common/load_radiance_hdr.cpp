#include "raytracing/common/load_radiance_hdr.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <logging.h>
#include <sstream>
#include <vector>

static const auto Log = logging::scope("RadianceHDR");

namespace raytracer
{
    namespace
    {
        using Byte = std::uint8_t;

        constexpr ASizeT RGBEBytes = 4;

        // the widths whose scanlines may be run-length encoded
        constexpr ASizeT MinEncodedWidth = 8;
        constexpr ASizeT MaxEncodedWidth = 0x7fff;

        // a code above 128 is a run of (code - 128) equal bytes, one up to 128 that many literal bytes
        constexpr ASizeT RunFlag = 128;

        // a mantissa step is 2^(e - 128 - 8)
        constexpr int ExponentOffset = 128 + 8;

        // larger images are rejected before they are allocated: 2^28 pixels (16384 x 16384)
        constexpr auto MaxPixels = static_cast<ASizeT>(1) << 28;

        // The next line from position on, without its '\n' (and a '\r' before it); false at the end of the data
        [[nodiscard]] bool readLine(const std::vector<Byte>& data, ASizeT& position, std::string& line)
        {
            const auto begin = data.begin() + static_cast<std::ptrdiff_t>(position);
            const auto end = std::find(begin, data.end(), static_cast<Byte>('\n'));
            if (end == data.end())
            {
                return false;
            }
            line.assign(begin, end);
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            position = static_cast<ASizeT>(end - data.begin()) + One<ASizeT>();
            return true;
        }

        // The texel of a pixel's RGBE bytes, each mantissa in the middle of its step (Radiance's reading); exponent 0
        // is black
        [[nodiscard]] Float4 decodePixel(const Byte* const rgbe) noexcept
        {
            if (rgbe[3] == 0)
            {
                return Zero<Float4>();
            }
            const auto mantissas = convert<Float4>(Int4(rgbe[0], rgbe[1], rgbe[2]));
            const auto step = std::ldexp(One<Float>(), static_cast<int>(rgbe[3]) - ExponentOffset);
            return zeroW(mantissas + Half<Float4>()) * Float4(step);
        }

        // Reads a run-length encoded scanline's components (the marker already read) into rgbe; false where a run
        // overruns the scanline or the data ends early
        [[nodiscard]] bool readEncodedScanline(
            const std::vector<Byte>& data, ASizeT& position, Byte* const rgbe, const ASizeT width
        ) noexcept
        {
            for (auto component = Zero<ASizeT>(); component < RGBEBytes; ++component)
            {
                auto index = Zero<ASizeT>();
                while (index < width)
                {
                    if (position >= data.size())
                    {
                        return false;
                    }
                    const ASizeT code = data[position++];
                    if (code > RunFlag)
                    {
                        const auto count = code - RunFlag;
                        if (count > width - index || position >= data.size())
                        {
                            return false;
                        }
                        const auto value = data[position++];
                        for (const auto end = index + count; index < end; ++index)
                        {
                            rgbe[index * RGBEBytes + component] = value;
                        }
                    }
                    else
                    {
                        if (code == Zero<ASizeT>() || code > width - index || code > data.size() - position)
                        {
                            return false;
                        }
                        for (const auto end = index + code; index < end; ++index)
                        {
                            rgbe[index * RGBEBytes + component] = data[position++];
                        }
                    }
                }
            }
            return true;
        }

        // Reads a flat scanline into rgbe, with the old-style run-length encoding: a pixel (1, 1, 1, n) repeats the one
        // before n times, n << 8 times after another such pixel, and so on. False where the data ends early or a repeat
        // has nothing to repeat or overruns the scanline
        [[nodiscard]] bool readFlatScanline(
            const std::vector<Byte>& data, ASizeT& position, Byte* const rgbe, const ASizeT width
        ) noexcept
        {
            constexpr ASizeT RepeatShiftStep = 8;
            constexpr ASizeT MaxRepeatShift = 24;
            auto shift = Zero<ASizeT>();
            auto index = Zero<ASizeT>();
            while (index < width)
            {
                if (data.size() - position < RGBEBytes)
                {
                    return false;
                }
                const auto* const pixel = data.data() + position;
                position += RGBEBytes;
                if (pixel[0] == 1 && pixel[1] == 1 && pixel[2] == 1)
                {
                    // no pixel is like this: its largest mantissa would lack the high bit
                    const auto count = static_cast<ASizeT>(pixel[3]) << shift;
                    if (index == Zero<ASizeT>() || shift > MaxRepeatShift || count > width - index)
                    {
                        return false;
                    }
                    for (const auto end = index + count; index < end; ++index)
                    {
                        std::copy_n(rgbe + (index - One<ASizeT>()) * RGBEBytes, RGBEBytes, rgbe + index * RGBEBytes);
                    }
                    shift += RepeatShiftStep;
                }
                else
                {
                    std::copy_n(pixel, RGBEBytes, rgbe + index * RGBEBytes);
                    ++index;
                    shift = Zero<ASizeT>();
                }
            }
            return true;
        }

        // Reads one scanline of width pixels into rgbe, run-length encoded or flat
        [[nodiscard]] bool readScanline(
            const std::vector<Byte>& data, ASizeT& position, Byte* const rgbe, const ASizeT width
        ) noexcept
        {
            // a run-length encoded scanline starts with 2, 2 and its width (high byte below 128); no pixel starts so
            if (width >= MinEncodedWidth && width <= MaxEncodedWidth && data.size() - position >= RGBEBytes
                && data[position] == 2 && data[position + 1] == 2 && (data[position + 2] & 0x80) == 0)
            {
                const auto encodedWidth =
                    static_cast<ASizeT>(data[position + 2]) << 8 | static_cast<ASizeT>(data[position + 3]);
                if (encodedWidth != width)
                {
                    return false;
                }
                position += RGBEBytes;
                return readEncodedScanline(data, position, rgbe, width);
            }
            return readFlatScanline(data, position, rgbe, width);
        }

        // An axis of the resolution line, "-Y", "+X" and so on: its letter and whether it runs up or to the right
        [[nodiscard]] bool parseAxis(const std::string& name, char& axis, bool& ascending)
        {
            if (name.size() != 2 || (name[0] != '+' && name[0] != '-') || (name[1] != 'X' && name[1] != 'Y'))
            {
                return false;
            }
            axis = name[1];
            ascending = name[0] == '+';
            return true;
        }
    }

    std::unique_ptr<HDRImage> loadRadianceHDR(const std::string& filename)
    {
        std::ifstream file(filename.c_str(), std::ios::binary | std::ios::ate);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return nullptr;
        }
        const auto size = file.tellg();
        if (size < 0)
        {
            Log.error([fn = filename] { return "reading file " + fn + " failed"; });
            return nullptr;
        }
        std::vector<Byte> data(static_cast<ASizeT>(size));
        file.seekg(0);
        file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (!file)
        {
            Log.error([fn = filename] { return "reading file " + fn + " failed"; });
            return nullptr;
        }

        const auto rejected = [&filename](const std::string& reason)
        {
            Log.error([fn = filename, reason] { return "File " + fn + " is not a Radiance HDR file: " + reason; });
            return nullptr;
        };

        // the header: "#?<program>", then lines of variables and comments up to an empty line
        auto position = Zero<ASizeT>();
        // the product of the header's exposures, by which the pixels' values were multiplied
        auto exposure = 1.0;
        std::string line;
        if (!readLine(data, position, line) || !line.starts_with("#?"))
        {
            return rejected("no #? line");
        }
        for (;;)
        {
            if (!readLine(data, position, line))
            {
                return rejected("the header doesn't end");
            }
            if (line.empty())
            {
                break;
            }
            constexpr std::string_view ExposureVariable = "EXPOSURE=";
            if (line.starts_with(ExposureVariable))
            {
                const auto value = std::strtod(line.c_str() + ExposureVariable.size(), nullptr);
                if (!(value > 0.0) || !std::isfinite(value))
                {
                    return rejected(line);
                }
                exposure *= value;
            }
            else if (line.starts_with("PRIMARIES=") || line.starts_with("COLORCORR="))
            {
                Log.warn([fn = filename, line] { return "Image " + fn + " is read as linear sRGB, without " + line; });
            }
            constexpr std::string_view FormatVariable = "FORMAT=";
            if (line.starts_with(FormatVariable))
            {
                const auto end = line.find_last_not_of(" \t");
                if (const auto format = line.substr(FormatVariable.size(), end + 1 - FormatVariable.size());
                    format != "32-bit_rle_rgbe")
                {
                    return rejected("format " + format);
                }
            }
        }

        // the resolution line: the axis of the scanlines (the slower one), then that of the pixels within them;
        // -Y runs from the top row down, +X from the left column
        std::string scanlineAxisName, pixelAxisName;
        auto scanlineCount = Zero<ASizeT>();
        auto pixelCount = Zero<ASizeT>();
        char scanlineAxis{}, pixelAxis{};
        bool scanlinesAscending{}, pixelsAscending{};
        if (!readLine(data, position, line))
        {
            return rejected("no resolution line");
        }
        std::istringstream resolutionLine(line);
        if (!(resolutionLine >> scanlineAxisName >> scanlineCount >> pixelAxisName >> pixelCount)
            || !parseAxis(scanlineAxisName, scanlineAxis, scanlinesAscending)
            || !parseAxis(pixelAxisName, pixelAxis, pixelsAscending) || scanlineAxis == pixelAxis
            || scanlineCount == Zero<ASizeT>() || pixelCount == Zero<ASizeT>() || scanlineCount > MaxPixels
            || pixelCount > MaxPixels / scanlineCount)
        {
            return rejected("resolution line '" + line + "'");
        }

        const auto transposed = scanlineAxis == 'X';
        const auto width = transposed ? scanlineCount : pixelCount;
        const auto height = transposed ? pixelCount : scanlineCount;
        auto loaded = std::make_unique<HDRImage>(Size2(width, height));
        auto* const texels = loaded->getData();
        // the image's column or row of an index along an axis of the file
        const auto along = [](const bool ascending, const ASizeT count, const ASizeT index)
        {
            return ascending ? index : count - One<ASizeT>() - index;
        };

        const auto scale = Float4(static_cast<Float>(1.0 / exposure));
        std::vector<Byte> rgbe(pixelCount * RGBEBytes);
        for (auto scanline = Zero<ASizeT>(); scanline < scanlineCount; ++scanline)
        {
            if (!readScanline(data, position, rgbe.data(), pixelCount))
            {
                Log.error([fn = filename, scanline]
                {
                    return "File " + fn + " is truncated or broken at scanline " + std::to_string(scanline);
                });
                return nullptr;
            }
            const auto scanlineIndex = along(scanlinesAscending, scanlineCount, scanline);
            for (auto pixel = Zero<ASizeT>(); pixel < pixelCount; ++pixel)
            {
                const auto pixelIndex = along(pixelsAscending, pixelCount, pixel);
                const auto column = transposed ? scanlineIndex : pixelIndex;
                const auto row = transposed ? pixelIndex : scanlineIndex;
                texels[row * width + column] = decodePixel(rgbe.data() + pixel * RGBEBytes) * scale;
            }
        }

        Log.info([fn = filename, width, height]
        {
            return "Image " + fn + "; " + std::to_string(width) + "x" + std::to_string(height) + " loaded.";
        });
        return loaded;
    }
}
