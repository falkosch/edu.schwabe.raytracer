#pragma once

#include "ColorSpace.h"
#include "SpectrumTable.h"

#include <raytracing/shading/spectral/Lamp.h>

#include <vectorization.h>

#include <memory>

namespace scenemodel
{
    using namespace vectorization;

    // A colour as the user picked it: the space and the values there, kept as picked and converted where the scene is
    // compiled (color_conversion.h). The spectral spaces (Blackbody, D65, IlluminantA, Lamp, NarrowBand, Emission) have no
    // luminance of their own: they stand for luminance 1. A light takes only the colour's chromaticity, its brightness
    // sets the amount; a light of a spectral colour emits its spectrum. A measured spectrum (Spectrum) has the
    // luminance of its colour under D65, as a surface of it has.
    struct Color
    {
        ColorSpace space{ColorSpace::LinearSRGB};
        Float3 values{One<Float3>()};
        // The lamp of the Lamp space
        raytracer::spectral::Lamp lamp{};
        // The table of the Spectrum and Emission spaces, shared by the colours that copy it (compared by its contents)
        std::shared_ptr<const SpectrumTable> spectrum{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const Color& other) const noexcept;

        [[nodiscard]] static Color linearSRGB(Float red, Float green, Float blue) noexcept;

        // The same value in every linear sRGB channel: a grey, or a scalar such as a roughness
        [[nodiscard]] static Color grey(Float value) noexcept;

        [[nodiscard]] static Color blackbody(Float kelvin) noexcept;

        // D65 or IlluminantA
        [[nodiscard]] static Color illuminant(ColorSpace space) noexcept;

        [[nodiscard]] static Color ofLamp(raytracer::spectral::Lamp lamp) noexcept;

        // Peak and full width at half maximum in nm (0 for a line)
        [[nodiscard]] static Color narrowBand(Float peak, Float width) noexcept;

        [[nodiscard]] static Color ofSpectrum(std::shared_ptr<const SpectrumTable> table) noexcept;

        // A measured emission (ColorSpace::Emission)
        [[nodiscard]] static Color ofEmission(std::shared_ptr<const SpectrumTable> table) noexcept;
    };
}
