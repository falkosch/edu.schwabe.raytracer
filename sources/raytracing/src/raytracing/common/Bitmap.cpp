#include "raytracing/common/Bitmap.h"
#include "raytracing/common/load_coded_image.h"
#include "raytracing/common/load_jpeg.h"
#include "raytracing/common/load_png.h"
#include "raytracing/common/save_png.h"
#include "../../stdafx.h"

#include <array>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <istream>
#include <limits>
#include <logging.h>
#include <string>
#include <vector>

static const auto Log = logging::scope("Bitmap");

namespace raytracer
{
    Bitmap::Bitmap() : resolution(One<ASizeT>()), stride()
    {
        init();
    }

    Bitmap::Bitmap(const Size2& resolution) : resolution(resolution), stride()
    {
        init();
    }

    Bitmap::~Bitmap() = default;

    Bitmap::VectorType::ValueType& Bitmap::operator[](const ASizeT index) noexcept
    {
        return data[index];
    }

    const Bitmap::VectorType::ValueType& Bitmap::operator[](const ASizeT index) const noexcept
    {
        return data[index];
    }

    Size2 Bitmap::getResolution() const noexcept
    {
        return resolution;
    }

    ASizeT Bitmap::getStride() const noexcept
    {
        return stride;
    }

    BITMAPINFO Bitmap::getBITMAPINFO() const noexcept
    {
        const BITMAPINFO sysBitmapInfo{
            {
                // bmiHeader
                DWORD{sizeof(BITMAPINFOHEADER)}, // biSize
                static_cast<LONG>(x(this->resolution)), // biWidth
                static_cast<LONG>(y(this->resolution)), // biHeight
                WORD{1}, // biPlanes
                WORD{(VectorType::SIZE * sizeof(VectorType::ValueType)) << ASizeT{3}}, // biBitCount
                DWORD{BI_RGB}, // biCompression
                static_cast<DWORD>(y(this->resolution) * this->stride), // biSizeImage
                LONG{0x0ec4}, // biXPelsPerMeter
                LONG{0x0ec4}, // biYPelsPerMeter
                DWORD{0}, // biClrUsed
                DWORD{0} // biClrImportant
            },
            {
                // bmiColors
                {0, 0, 0, 0} // [0]
            }
        };
        return sysBitmapInfo;
    }

    BITMAP Bitmap::getBITMAP() const noexcept
    {
        const auto [bmiHeader, bmiColors] = this->getBITMAPINFO();
        const BITMAP sysBitmap{
            LONG{0}, // bmType
            bmiHeader.biWidth, // bmWidth
            bmiHeader.biHeight, // bmHeight
            static_cast<LONG>(this->stride), // bmWidthBytes
            bmiHeader.biPlanes, // bmPlanes
            bmiHeader.biBitCount, // bmBitsPixel
            static_cast<LPVOID>(this->data.get()) // bmBits
        };
        return sysBitmap;
    }

    void Bitmap::init()
    {
        this->stride = bitPad(x(resolution) * VectorType::SIZE, VectorType::SIZE);
        // zeros: the padding at the end of each scanline, which nothing writes, goes into the files as it is
        this->data = std::make_unique<VectorType::ValueType[]>(this->stride * y(resolution));
    }

    namespace
    {
        // The next number of a PPM file's header, after white space and comments (from a # to the line's end)
        [[nodiscard]] bool readPPMNumber(std::istream& file, ASizeT& number)
        {
            while ((file >> std::ws).peek() == '#')
            {
                file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            }
            return static_cast<bool>(file >> number);
        }

        // Whether the file's rest, from where it is read next, holds that many pixels of the size in bytes: asked
        // before anything of a header's size is allocated
        [[nodiscard]] bool holdsPixels(
            std::istream& file, const ASizeT width, const ASizeT height, const ASizeT pixelSize
        )
        {
            const auto dataStart = file.tellg();
            file.seekg(0, std::ios::end);
            const auto dataEnd = file.tellg();
            file.seekg(dataStart);
            return file && dataEnd >= dataStart
                && width <= static_cast<ASizeT>(dataEnd - dataStart) / pixelSize / height;
        }
    }

    std::unique_ptr<Bitmap> Bitmap::loadPPM(const std::string& filename)
    {
        std::ifstream file(filename.c_str(), std::ios::binary);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return nullptr;
        }

        // grab first two chars of the file and make sure that it has the
        // correct magic cookie for a raw PPM file.
        std::array<char, 2> magic{};
        file.read(magic.data(), static_cast<std::streamsize>(magic.size()));
        if (!file || magic[0] != 'P' || magic[1] != '6')
        {
            Log.error([fn = filename] { return "File " + fn + " is not a raw PPM file"; });
            return nullptr;
        }

        // grab the three elements in the header (width, height, maxval), whatever lines they are on
        auto width = Zero<ASizeT>();
        auto height = Zero<ASizeT>();
        if (!readPPMNumber(file, width) || !readPPMNumber(file, height) || width == Zero<ASizeT>()
            || height == Zero<ASizeT>())
        {
            Log.error([fn = filename] { return "File " + fn + " has no image size in its PPM header"; });
            return nullptr;
        }

        using BitmapValueType = VectorType::ValueType;
        constexpr auto scaleMax = std::numeric_limits<BitmapValueType>::max();

        // a byte per value: files with a maximum above 255 hold two
        auto rawMaxValue = Zero<ASizeT>();
        if (!readPPMNumber(file, rawMaxValue) || rawMaxValue == Zero<ASizeT>() || rawMaxValue > ASizeT{scaleMax})
        {
            Log.error([fn = filename] { return "File " + fn + " is not a PPM file of 8 bits per channel"; });
            return nullptr;
        }

        // one white space character ends the header, or a Windows line end
        if (file.get() == '\r' && file.peek() == '\n')
        {
            file.get();
        }
        const Size2 resolution(width, height);
        if (!holdsPixels(file, width, height, VectorType::SIZE))
        {
            Log.error([fn = filename] { return "File " + fn + " is truncated"; });
            return nullptr;
        }

        // grab all the image data in one fell swoop.
        const auto rawStride = VectorType::SIZE * x(resolution);
        auto raw = std::vector<char, AlignedAllocator<char>>(rawStride * y(resolution));
        file.read(&raw[Zero<ASizeT>()], static_cast<std::streamsize>(raw.size()));
        if (!file)
        {
            Log.error([fn = filename] { return "File " + fn + " is truncated"; });
            return nullptr;
        }
        file.close();

        auto loaded = std::make_unique<Bitmap>(resolution);

        // from [0, the file's maximum] to [0, 255], rounded: times 255 first, which is exact, so that a half between
        // two values (50 of 100) stays one in either precision
        const auto largest = Float4(static_cast<Float>(scaleMax));
        const auto rawLargest = Float4(static_cast<Float>(rawMaxValue));
        const auto heighti = convert<int>(y(resolution));

#pragma omp parallel for
        for (auto i = Zero<int>(); i < heighti; ++i)
        {
            const auto scanline = i * loaded->stride;
            const auto scanlineRaw = rawStride * (y(resolution) - i - One<ASizeT>());

            for (auto j = VectorIndices::X; j < rawStride; j += VectorType::SIZE)
            {
                const auto rawData = &raw[scanlineRaw + j];
                const auto rawTexel = convert<Float4>(Int4(
                    static_cast<BitmapValueType>(*rawData), static_cast<BitmapValueType>(*(rawData + 1)),
                    static_cast<BitmapValueType>(*(rawData + 2))
                ));
                const auto texel = convert<Int4>(min(rawTexel * largest / rawLargest, largest));

                // swap r,g,b to b,g,r
                BitmapValueType* dataLoaded = &loaded->data[scanline + j];
                *dataLoaded++ = static_cast<BitmapValueType>(z(texel));
                *dataLoaded++ = static_cast<BitmapValueType>(y(texel));
                *dataLoaded = static_cast<BitmapValueType>(x(texel));
            }
        }

        Log.info([fn = filename, rx = x(resolution), ry = y(resolution)]
        {
            return "Image " + fn + "; " + std::to_string(rx) + "x" + std::to_string(ry) + " loaded.";
        });
        return loaded;
    }

    std::unique_ptr<Bitmap> Bitmap::loadBMP(const std::string& filename)
    {
        std::ifstream file(filename.c_str(), std::ios::binary);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return nullptr;
        }

        BITMAPFILEHEADER fileHeader{};
        BITMAPINFOHEADER infoHeader{};
        file.read(reinterpret_cast<char*>(&fileHeader), sizeof(BITMAPFILEHEADER));
        file.read(reinterpret_cast<char*>(&infoHeader), sizeof(BITMAPINFOHEADER));
        if (!file || fileHeader.bfType != static_cast<WORD>(0x4d42) || infoHeader.biSize < sizeof(BITMAPINFOHEADER))
        {
            Log.error([fn = filename] { return "File " + fn + " is not a BMP file"; });
            return nullptr;
        }
        constexpr auto bitCount = (VectorType::SIZE * sizeof(VectorType::ValueType)) << ASizeT{3};
        if (infoHeader.biPlanes != WORD{1} || infoHeader.biBitCount != bitCount
            || infoHeader.biCompression != BI_RGB || infoHeader.biWidth <= LONG{0}
            || infoHeader.biHeight == LONG{0})
        {
            Log.error([fn = filename] { return "File " + fn + " is not an uncompressed 24-bit BMP file"; });
            return nullptr;
        }

        // a negative height stores the top scanline first
        const auto topDown = infoHeader.biHeight < LONG{0};
        const auto height = static_cast<ASizeT>(std::abs(static_cast<long long>(infoHeader.biHeight)));
        const auto width = static_cast<ASizeT>(infoHeader.biWidth);
        file.seekg(static_cast<std::streamoff>(fileHeader.bfOffBits));
        if (!holdsPixels(file, width, height, VectorType::SIZE))
        {
            Log.error([fn = filename] { return "File " + fn + " is truncated"; });
            return nullptr;
        }
        auto loaded = std::make_unique<Bitmap>(Size2(width, height));

        // the file pads its scanlines to 4 bytes as the bitmap does
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            const auto scanline = topDown ? height - row - One<ASizeT>() : row;
            file.read(
                reinterpret_cast<char*>(&loaded->data[scanline * loaded->stride]),
                static_cast<std::streamsize>(loaded->stride)
            );
        }
        if (!file)
        {
            Log.error([fn = filename] { return "File " + fn + " is truncated"; });
            return nullptr;
        }

        Log.info([fn = filename, rx = x(loaded->resolution), ry = height]
        {
            return "Image " + fn + "; " + std::to_string(rx) + "x" + std::to_string(ry) + " loaded.";
        });
        return loaded;
    }

    std::unique_ptr<Bitmap> Bitmap::loadPNG(const std::string& filename)
    {
        return loadCoded(filename, &raytracer::loadPNG);
    }

    std::unique_ptr<Bitmap> Bitmap::loadJPEG(const std::string& filename)
    {
        return loadCoded(filename, &raytracer::loadJPEG);
    }

    std::unique_ptr<Bitmap> Bitmap::loadCoded(const std::string& filename, const CodedImageLoader decode)
    {
        auto width = Zero<int>();
        auto height = Zero<int>();
        std::vector<unsigned char> bgrData;
        return decode(filename, width, height, bgrData) ? ofTexels(filename, width, height, bgrData) : nullptr;
    }

    std::unique_ptr<Bitmap>
    Bitmap::decodeCoded(const std::span<const unsigned char> file, const std::string& name)
    {
        auto width = Zero<int>();
        auto height = Zero<int>();
        std::vector<unsigned char> bgrData;
        return decodeCodedImage(file, name, width, height, bgrData) ? ofTexels(name, width, height, bgrData) : nullptr;
    }

    std::unique_ptr<Bitmap> Bitmap::ofTexels(
        const std::string& name, const int width, const int height, const std::vector<unsigned char>& bgrData
    )
    {
        auto loaded = std::make_unique<Bitmap>(Size2(static_cast<ASizeT>(width), static_cast<ASizeT>(height)));
        assert(bgrData.size() == loaded->stride * y(loaded->resolution));
        std::memcpy(loaded->data.get(), bgrData.data(), bgrData.size());

        Log.info([fn = name, width, height]
                 { return "Image " + fn + "; " + std::to_string(width) + "x" + std::to_string(height) + " loaded."; });
        return loaded;
    }

    bool Bitmap::saveAsPNG(const std::string& filename) const
    {
        return savePNG(
            filename, static_cast<int>(x(resolution)), static_cast<int>(y(resolution)),
            static_cast<int>(stride), data.get()
        );
    }

    bool Bitmap::saveAsBMP(const std::string& filename) const
    {
        std::ofstream file(filename.c_str(), std::ios::binary | std::ios::trunc);
        if (!file.is_open())
        {
            Log.error([fn = filename] { return "opening file " + fn + " failed"; });
            return false;
        }

        const auto [bmiHeader, bmiColors] = getBITMAPINFO();
        BITMAPFILEHEADER bmfh;
        bmfh.bfType = static_cast<WORD>(0x4d42); // == "BM"
        bmfh.bfReserved1 = bmfh.bfReserved2 = Zero<WORD>();
        bmfh.bfOffBits = static_cast<DWORD>(sizeof(BITMAPFILEHEADER)) + bmiHeader.biSize;
        bmfh.bfSize = bmfh.bfOffBits + bmiHeader.biSizeImage;

        file.write(reinterpret_cast<const char*>(&bmfh), sizeof(BITMAPFILEHEADER));
        file.write(reinterpret_cast<const char*>(&bmiHeader), static_cast<std::streamsize>(bmiHeader.biSize));
        file.write(
            reinterpret_cast<const char*>(this->data.get()), static_cast<std::streamsize>(bmiHeader.biSizeImage)
        );

        file.flush();
        file.close();
        return file.good();
    }
}
