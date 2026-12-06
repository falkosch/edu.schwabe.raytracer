#include "save_image_file.h"
#include "stdafx.h"

#include "image_file_format.h"

#include <logging.h>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    bool saveImageFile(
        const std::string& filename, const HDRImage& sceneLinear, const Bitmap& displayed,
        const EXRPixelType exrPixelType
    )
    {
        switch (imageFileFormat(filename))
        {
        case ImageFileFormat::PNG: return displayed.saveAsPNG(filename);
        case ImageFileFormat::BMP: return displayed.saveAsBMP(filename);
        case ImageFileFormat::PFM: return sceneLinear.saveAsPFM(filename);
        case ImageFileFormat::RadianceHDR: return sceneLinear.saveAsHDR(filename);
        case ImageFileFormat::OpenEXR: return sceneLinear.saveAsEXR(filename, exrPixelType);
        case ImageFileFormat::Unknown: break;
        }
        Log.error([filename] { return "Unknown image format of " + filename + " (png, bmp, pfm, hdr or exr)"; });
        return false;
    }
}
