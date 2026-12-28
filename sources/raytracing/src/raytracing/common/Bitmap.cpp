#include "raytracing/common/Bitmap.h"
#include "raytracing/common/load_coded_image.h"
#include "raytracing/common/load_jpeg.h"
#include "raytracing/common/load_png.h"
#include "raytracing/common/save_png.h"
#include "../../stdafx.h"

#include <cassert>
#include <cstring>
#include <fstream>
#include <logging.h>
#include <sstream>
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
        std::string magic;
        getline(file, magic);
        if (magic.substr(Zero<ASizeT>(), Two<ASizeT>()) != "P6")
        {
            Log.error([fn = filename] { return "File " + fn + " is not a raw PPM file"; });
            return nullptr;
        }

        // grab the three elements in the header (width, height, maxval).
        // where the file ends in a comment, the line stays that comment: the stream ends the loop
        std::string dimensions;
        do
        {
            getline(file, dimensions);
        }
        while (file && dimensions[Zero<ASizeT>()] == '#');

        Size2 resolution;
        std::stringstream dimensionsStream(dimensions);
        dimensionsStream >> resolution[VectorIndices::X] >> resolution[VectorIndices::Y];
        if (!file || !dimensionsStream || x(resolution) == Zero<ASizeT>() || y(resolution) == Zero<ASizeT>())
        {
            Log.error([fn = filename] { return "File " + fn + " has no image size in its PPM header"; });
            return nullptr;
        }

        using BitmapValueType = VectorType::ValueType;
        using BitmapValueLimits = std::numeric_limits<BitmapValueType>;
        constexpr BitmapValueType scaleMin = BitmapValueLimits::lowest();
        constexpr BitmapValueType scaleMax = BitmapValueLimits::max();

        // a byte per value: files with a maximum above 255 hold two
        std::string max;
        getline(file, max);
        auto rawMaxValue = Zero<ASizeT>();
        std::stringstream maxStream(max);
        maxStream >> rawMaxValue;
        if (!file || !maxStream || rawMaxValue == Zero<ASizeT>() || rawMaxValue > ASizeT{scaleMax})
        {
            Log.error([fn = filename] { return "File " + fn + " is not a PPM file of 8 bits per channel"; });
            return nullptr;
        }

        // the pixels the rest of the file holds, before anything of the header's size is allocated
        const auto dataStart = file.tellg();
        file.seekg(0, std::ios::end);
        const auto filePixels = static_cast<ASizeT>(file.tellg() - dataStart) / VectorType::SIZE;
        file.seekg(dataStart);
        if (!file || x(resolution) > filePixels / y(resolution))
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

        const auto scale = Int4((scaleMax - scaleMin) / convert<Int4::ValueType>(rawMaxValue));
        const auto scaleOffset = Int4(-convert<Int4::ValueType>(scaleMin));
        const auto heighti = convert<int>(y(resolution));

#pragma omp parallel for
        for (auto i = Zero<int>(); i < heighti; ++i)
        {
            const auto scanline = i * loaded->stride;
            const auto scanlineRaw = rawStride * (y(resolution) - i - One<ASizeT>());

            for (auto j = VectorIndices::X; j < rawStride; j += VectorType::SIZE)
            {
                const auto rawData = &raw[scanlineRaw + j];
                const auto texel = (Int4(
                            static_cast<BitmapValueType>(*rawData), static_cast<BitmapValueType>(*(rawData + 1)),
                            static_cast<BitmapValueType>(*(rawData + 2))
                        )
                        + scaleOffset)
                    * scale;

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
        const auto height = static_cast<ASizeT>(topDown ? -infoHeader.biHeight : infoHeader.biHeight);
        auto loaded = std::make_unique<Bitmap>(Size2(static_cast<ASizeT>(infoHeader.biWidth), height));

        // the file pads its scanlines to 4 bytes as the bitmap does
        file.seekg(static_cast<std::streamoff>(fileHeader.bfOffBits));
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
