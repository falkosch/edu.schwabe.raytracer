#pragma once

namespace raytracerui
{
    // The formats the UI saves its images in, by the file's extension (imageFileFormat)
    enum class ImageFileFormat
    {
        Unknown,

        // 8 bits per channel, the image as displayed (after the view transform)
        PNG,
        BMP,

        // scene-referred, before the view transform: Portable Float Map, Radiance RGBE, OpenEXR
        PFM,
        RadianceHDR,
        OpenEXR,
    };
}
