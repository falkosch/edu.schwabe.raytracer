#include "scenemodel/device_palette.h"
#include "../stdafx.h"

namespace scenemodel
{
    raytracer::color::Palette devicePalette(const raytracer::spectral::Sensor sensor) noexcept
    {
        using raytracer::color::Palette;
        using raytracer::spectral::Sensor;
        switch (sensor)
        {
        case Sensor::MultialkaliIntensifier: return Palette::GreenPhosphor;
        case Sensor::GalliumArsenideIntensifier: return Palette::WhitePhosphor;
        case Sensor::Thermal: return Palette::Iron;
        default: return Palette::WhiteHot;
        }
    }
}
