#pragma once

#include "HeatSurroundings.h"
#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    // What a context of a thermal camera knows of heat at its wavelengths: Planck's law and the surroundings. All
    // radiances are per a blackbody's of ReferenceTemperature at each wavelength, so that they are about 1, as light's
    // are, and a blackbody of that temperature is 1 at every wavelength.
    // The rays carry what is above (or below) the air's heat, the primary ones' light alone gets it back: in an
    // enclosure of the air's temperature every surface shows that whatever it reflects (Kirchhoff), so by the
    // transport's linearity only what is warmer or colder adds anything, and what no ray looks for is as warm as the
    // air. The samples of what has the air's temperature have no noise then (with the whole heat, the reflections at
    // the edges of round things had 1 to 3 K of it)
    class HeatContext
    {
    public:
        static constexpr auto ReferenceTemperature = static_cast<Float>(300);

        // light: the context of the scene's light at the radiometer's wavelengths (SceneShader::createSpectralContext),
        // where light warms the scene; null where it doesn't
        HeatContext(
            const Float8& wavelengths, const HeatSurroundings& surroundings,
            std::shared_ptr<const SpectralContext> light = nullptr
        ) noexcept;

        [[nodiscard]] const HeatSurroundings& getHeatSurroundings() const noexcept;

        [[nodiscard]] const SpectralContext* getLight() const noexcept;

        // A blackbody's radiance at the kelvins (0 and below: none)
        [[nodiscard]] spectral::Spectrum blackbody(Float kelvin) const noexcept;

        // A blackbody's of the air's temperature
        [[nodiscard]] const spectral::Spectrum& surroundings() const noexcept;

        // A blackbody's above the air's (below 0 for a colder one)
        [[nodiscard]] spectral::Spectrum excess(Float kelvin) const noexcept;

        // What a ray in the unit direction finds that hits nothing, above the air's: nothing, or above the horizon the
        // sky's (below 0): its emissivity along the zenith's way through the air grows as the way does, by the air mass
        // 1 / sin of the elevation (1 - (1 - e)^m)
        [[nodiscard]] spectral::Spectrum backgroundExcess(const Float4& direction) const noexcept;

        // What an open sky's air lets through of what lies beyond it in the unit direction, per wavelength: all without
        // an open sky, nothing at and below the horizon
        [[nodiscard]] spectral::SpectralVector passedBySky(const Float4& direction) const noexcept;

        // What the air lets through of what a ray carries over the scene's units, one share for the band: water vapour
        // takes about 6 % over 100 m on a mild day. The formula that FLIR's cameras correct their images by (Minkina
        // and Dudzik 2009, "Infrared Thermography", 3.2; its constants as the cameras' files give them); all of it
        // without water vapour. (The air is as warm as what the rays' heat counts from: what it radiates itself is
        // nothing)
        [[nodiscard]] Float passedByAir(Float distance) const noexcept;

    private:
        // Planck's exponents times the temperature, and what the reference's are in the law (exp(x / T) - 1)
        Float8 exponents;
        Float8 references;
        HeatSurroundings heatSurroundings;
        std::shared_ptr<const SpectralContext> light;
        spectral::Spectrum air;
        // the logarithm of what the sky lets through at the zenith
        Float8 skyLogarithms;
        bool openSky;
        // passedByAir's exponents per square root of the scene's units
        Float2 airExponents{Zero<Float2>()};
    };
}
