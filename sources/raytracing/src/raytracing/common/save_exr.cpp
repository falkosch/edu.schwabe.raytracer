#include "raytracing/common/save_exr.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <array>
#include <logging.h>
#include <tinyexr.h>
#include <vector>

static const auto Log = logging::scope("EXR");

namespace raytracer
{
    bool saveEXR(const HDRImage& image, const std::string& filename, const EXRPixelType pixelType)
    {
        const auto resolution = image.getResolution();
        const auto width = x(resolution);
        const auto height = y(resolution);
        const auto count = width * height;

        // the channels planar, named in the order the format sorts them (B, G, R); the file's top row first, the
        // image's bottom row first
        constexpr ASizeT Channels = 3;
        std::array<std::vector<float>, Channels> planes;
        for (auto& plane : planes)
        {
            plane.resize(count);
        }
        const auto* const texels = image.getData();
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            const auto* const scanline = texels + (height - One<ASizeT>() - row) * width;
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto& texel = scanline[column];
                const auto index = row * width + column;
                planes[0][index] = static_cast<float>(z(texel));
                planes[1][index] = static_cast<float>(y(texel));
                planes[2][index] = static_cast<float>(x(texel));
            }
        }
        std::array<float*, Channels> planePointers{planes[0].data(), planes[1].data(), planes[2].data()};

        std::array<EXRChannelInfo, Channels> channels{};
        channels[0].name[0] = 'B';
        channels[1].name[0] = 'G';
        channels[2].name[0] = 'R';
        // what the planes hold, and what the file stores
        std::array<int, Channels> inputTypes{};
        inputTypes.fill(TINYEXR_PIXELTYPE_FLOAT);
        std::array<int, Channels> storedTypes{};
        storedTypes.fill(pixelType == EXRPixelType::Half ? TINYEXR_PIXELTYPE_HALF : TINYEXR_PIXELTYPE_FLOAT);

        EXRHeader header;
        InitEXRHeader(&header);
        header.compression_type = TINYEXR_COMPRESSIONTYPE_ZIP;
        header.num_channels = static_cast<int>(Channels);
        header.channels = channels.data();
        header.pixel_types = inputTypes.data();
        header.requested_pixel_types = storedTypes.data();

        EXRImage exrImage;
        InitEXRImage(&exrImage);
        exrImage.num_channels = static_cast<int>(Channels);
        exrImage.images = reinterpret_cast<unsigned char**>(planePointers.data());
        exrImage.width = static_cast<int>(width);
        exrImage.height = static_cast<int>(height);

        // the header and the image point to the arrays above: nothing to free but the error message
        const char* error = nullptr;
        if (SaveEXRImageToFile(&exrImage, &header, filename.c_str(), &error) != TINYEXR_SUCCESS)
        {
            const std::string message = error ? error : "unknown error";
            FreeEXRErrorMessage(error);
            Log.error([fn = filename, message] { return "saving " + fn + " failed: " + message; });
            return false;
        }
        return true;
    }
}
