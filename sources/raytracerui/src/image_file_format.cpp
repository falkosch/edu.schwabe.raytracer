#include "image_file_format.h"
#include "stdafx.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace raytracerui
{
    ImageFileFormat imageFileFormat(const std::string& filename)
    {
        auto extension = std::filesystem::path(filename).extension().string();
        std::ranges::transform(extension, extension.begin(), [](const unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        if (extension == ".png") return ImageFileFormat::PNG;
        if (extension == ".bmp") return ImageFileFormat::BMP;
        if (extension == ".pfm") return ImageFileFormat::PFM;
        if (extension == ".hdr") return ImageFileFormat::RadianceHDR;
        if (extension == ".exr") return ImageFileFormat::OpenEXR;
        return ImageFileFormat::Unknown;
    }

    bool isHighDynamicRange(const ImageFileFormat format) noexcept
    {
        return format == ImageFileFormat::PFM || format == ImageFileFormat::RadianceHDR
            || format == ImageFileFormat::OpenEXR;
    }
}
