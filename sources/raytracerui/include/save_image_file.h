#pragma once

#include <raytracing.h>

#include <string>

namespace raytracerui
{
    // Saves an image in the format of the file's extension (imageFileFormat): PNG and BMP the displayed bitmap (8 bits,
    // after the view transform and the exposure), PFM, Radiance HDR and OpenEXR (as exrPixelType) the image before
    // them, scene-referred (the render's sRGB-linear image). False for other extensions and when saving fails
    [[nodiscard]] bool saveImageFile(
        const std::string& filename, const raytracer::HDRImage& sceneLinear, const raytracer::Bitmap& displayed,
        raytracer::EXRPixelType exrPixelType
    );
}
