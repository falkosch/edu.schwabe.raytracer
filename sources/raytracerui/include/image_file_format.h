#pragma once

#include "ImageFileFormat.h"

#include <string>

namespace raytracerui
{
    // The format of a file by its extension, in any case: .png, .bmp, .pfm, .hdr, .exr; Unknown for others and none
    [[nodiscard]] ImageFileFormat imageFileFormat(const std::string& filename);

    // Whether the format holds the image scene-referred (PFM, Radiance HDR, OpenEXR)
    [[nodiscard]] bool isHighDynamicRange(ImageFileFormat format) noexcept;
}
