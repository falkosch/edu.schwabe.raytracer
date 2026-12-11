#include "raytracing/common/save_exr.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/SpectralImage.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <array>
#include <cstring>
#include <logging.h>
#include <tinyexr.h>
#include <vector>

static const auto Log = logging::scope("EXR");

namespace raytracer
{
    namespace
    {
        // A string attribute of the header: its value without a terminating zero, as OpenEXR's string attributes are
        struct StringAttribute
        {
            const char* name;
            std::string value;
        };

        // Writes the planes (the file's top row first) as the named channels of one part of scanlines, ZIP compressed,
        // with the attributes; the names in the order the format sorts them
        [[nodiscard]] bool writeEXR(
            const std::vector<std::string>& names, std::vector<std::vector<float>>& planes, const ASizeT width,
            const ASizeT height, const EXRPixelType pixelType, const std::vector<StringAttribute>& attributes,
            const std::string& filename
        )
        {
            const auto channelCount = names.size();
            std::vector<float*> planePointers(channelCount);
            std::vector<EXRChannelInfo> channels(channelCount);
            for (auto c = Zero<ASizeT>(); c < channelCount; ++c)
            {
                planePointers[c] = planes[c].data();
                std::memset(&channels[c], 0, sizeof(EXRChannelInfo));
                names[c].copy(channels[c].name, sizeof(channels[c].name) - One<ASizeT>());
            }
            // what the planes hold, and what the file stores
            std::vector inputTypes(channelCount, TINYEXR_PIXELTYPE_FLOAT);
            std::vector storedTypes(
                channelCount, pixelType == EXRPixelType::Half ? TINYEXR_PIXELTYPE_HALF : TINYEXR_PIXELTYPE_FLOAT
            );
            std::vector<EXRAttribute> customAttributes(attributes.size());
            for (auto a = Zero<ASizeT>(); a < attributes.size(); ++a)
            {
                auto& attribute = customAttributes[a];
                std::memset(&attribute, 0, sizeof(EXRAttribute));
                std::string{attributes[a].name}.copy(attribute.name, sizeof(attribute.name) - One<ASizeT>());
                std::string{"string"}.copy(attribute.type, sizeof(attribute.type) - One<ASizeT>());
                attribute.value =
                    reinterpret_cast<unsigned char*>(const_cast<char*>(attributes[a].value.data()));
                attribute.size = static_cast<int>(attributes[a].value.size());
            }

            EXRHeader header;
            InitEXRHeader(&header);
            header.compression_type = TINYEXR_COMPRESSIONTYPE_ZIP;
            header.num_channels = static_cast<int>(channelCount);
            header.channels = channels.data();
            header.pixel_types = inputTypes.data();
            header.requested_pixel_types = storedTypes.data();
            header.num_custom_attributes = static_cast<int>(customAttributes.size());
            header.custom_attributes = customAttributes.empty() ? nullptr : customAttributes.data();

            EXRImage exrImage;
            InitEXRImage(&exrImage);
            exrImage.num_channels = static_cast<int>(channelCount);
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

        // The RGB image's x, y and z as the planes of B, G and R (the order the format sorts them), the file's top row
        // first, the image's bottom row first
        void rgbPlanes(const HDRImage& image, std::vector<std::vector<float>>& planes)
        {
            const auto resolution = image.getResolution();
            const auto width = x(resolution);
            const auto height = y(resolution);
            for (auto c = Zero<ASizeT>(); c < 3; ++c)
            {
                planes[c].resize(width * height);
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
        }
    }

    bool saveEXR(const HDRImage& image, const std::string& filename, const EXRPixelType pixelType)
    {
        constexpr ASizeT Channels = 3;
        std::vector<std::vector<float>> planes(Channels);
        rgbPlanes(image, planes);
        const auto resolution = image.getResolution();
        return writeEXR({"B", "G", "R"}, planes, x(resolution), y(resolution), pixelType, {}, filename);
    }

    bool saveSpectralEXR(const SpectralImage& image, const HDRImage& rgb, const std::string& filename)
    {
        const auto resolution = image.getResolution();
        if (x(rgb.getResolution()) != x(resolution) || y(rgb.getResolution()) != y(resolution))
        {
            Log.error([fn = filename] { return "not saving " + fn + ": the spectral and RGB images differ in size"; });
            return false;
        }
        const auto width = x(resolution);
        const auto height = y(resolution);
        constexpr auto Bins = spectral::SPECTRAL_SAMPLES;
        std::vector<std::vector<float>> planes(3 + Bins);
        rgbPlanes(rgb, planes);
        std::vector<std::string> names{"B", "G", "R"};
        for (auto bin = Zero<ASizeT>(); bin < Bins; ++bin)
        {
            // whole nm: the layout's decimal comma isn't needed
            names.push_back("S0." + std::to_string(std::lround(SpectralImage::binCenter(bin))) + "nm");
            planes[3 + bin].resize(width * height);
        }

        // per the integral of y-bar over the visible range (106.86 nm)
        const auto scale = Float8(spectral::makeBinnedXYZContext().rcpYBarSum);
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            const auto imageRow = height - One<ASizeT>() - row;
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto bins = image[imageRow * width + column] * scale;
                const auto index = row * width + column;
                for (auto bin = Zero<ASizeT>(); bin < Bins; ++bin)
                {
                    planes[3 + bin][index] = static_cast<float>(bins[bin]);
                }
            }
        }
        return writeEXR(
            names, planes, width, height, EXRPixelType::Float,
            {{"spectralLayoutVersion", "1.0"}, {"emissiveUnits", "W.m^-2.sr^-1"}}, filename
        );
    }
}
