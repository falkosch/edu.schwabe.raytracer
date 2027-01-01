#pragma once

#include "hosek_wilkie_data.h"

#include "../spectral/TabulatedSpectrum.h"

#include <vectorization.h>

#include <array>
#include <memory>

namespace raytracer::sky
{
    using namespace vectorization;

    // The clear sky of Hosek and Wilkie's spectral model (2012) for one solar elevation, turbidity and ground albedo,
    // and their sun (2013), in the model's units (W / (m^2 sr nm)) and in the sky's frame: y up, the sun at azimuth 0
    // (towards -z). Its values per band, 320 to 720 nm 40 nm apart (HosekWilkieBands), come in two blocks of 8 lanes,
    // the lanes beyond the last band repeating it: spectrum(...) gives them at any wavelengths, linear between the
    // bands and held beyond them (the model ends at 720 nm, where the eye hardly sees; its reference code falls to 0 at
    // 760). Below the horizon lies the ground: Lambertian, of the albedo, lit by the sky and the sun without shadows.
    class HosekWilkieSky
    {
    public:
        using BandBlocks = std::array<Float8, 2>;

        // The sun's angular radius, which the solar radiance was fitted for (0.51 degrees across)
        static constexpr double SolarRadius = 0.0044505895925855405;

        // elevation: the sun's above the horizon (radians, within [0, pi / 2]: the model has no twilight); turbidity:
        // the haze, within [1, 10]; albedo: the ground's per band, within [0, 1]
        HosekWilkieSky(Float elevation, Float turbidity, const std::array<double, HosekWilkieBands>& albedo);

        // The radiance per band towards a unit direction in the sky's frame (the ground's below the horizon)
        [[nodiscard]] BandBlocks radiance(const Float4& direction) const noexcept;

        // The luminance of that radiance (luminanceOf)
        [[nodiscard]] Float luminance(const Float4& direction) const noexcept;

        // The irradiance per band on a surface facing up, by the sky alone and by the sun alone
        [[nodiscard]] const BandBlocks& skyIrradiance() const noexcept;
        [[nodiscard]] const BandBlocks& sunIrradiance() const noexcept;

        // The sun's irradiance on a surface facing it, its disc's radiance (limb darkened) over its solid angle, as a
        // spectrum per nm: a directional light's of the sun's angular radius
        [[nodiscard]] const std::shared_ptr<const spectral::TabulatedSpectrum>& sunSpectrum() const noexcept;

        // The unit direction towards the sun in the sky's frame
        [[nodiscard]] Float4 sunDirection() const noexcept;

        [[nodiscard]] Float elevation() const noexcept;
        [[nodiscard]] Float turbidity() const noexcept;
        [[nodiscard]] const std::array<double, HosekWilkieBands>& albedo() const noexcept;

        // Band values at the wavelengths (nm): linear between the bands, held beyond them
        [[nodiscard]] static Float8 spectrum(const BandBlocks& bands, const Float8& wavelengths) noexcept;

        // The luminance of band values, as spectrumToXYZ's Y of their spectrum, averaged over the hero wavelengths of
        // one wavelength step (as the illuminants' scale: white D65 of luminance 1 displays as white)
        [[nodiscard]] static Float luminanceOf(const BandBlocks& bands) noexcept;

        // The solar radiance per nm at the center of the sun's disc for a band (0 to 10), seen at an elevation
        // (radians, within [0, pi / 2]) through a turbidity: the 2013 model's polynomials, without the limb darkening
        [[nodiscard]] static double solarRadiance(ASizeT band, Float turbidity, double elevation) noexcept;

        // The limb darkening's mean over the sun's disc for a band: its polynomial in the cosine across the disc,
        // integrated over the disc's projected area
        [[nodiscard]] static double meanLimbDarkening(ASizeT band) noexcept;

        // The limb darkening for a band where the cosine at the sun's surface is mu (1 in the disc's middle, 0 at its
        // rim): the polynomial's value, 1 in the middle
        [[nodiscard]] static double limbDarkeningAt(ASizeT band, double mu) noexcept;

        // The limb darkening at the wavelengths (nm; linear between the bands, held beyond them, so a sensor's infrared
        // takes the curve of 720 nm, which is steeper than the infrared's own) as a polynomial in the cosine at the
        // sun's surface, mu = sqrt(1 - sin^2(angle from the disc's middle) / sin^2(angular radius)): the coefficients
        // of mu^0 to mu^5, over the polynomial's mean over the solid angle of a disc of the angular radius (radians).
        // So a disc of the mean radiance times it keeps its light, a small one as a large one (a sun seen from near by)
        using LimbDarkening = std::array<Float8, 6>;
        [[nodiscard]] static LimbDarkening limbDarkening(const Float8& wavelengths, Float angularRadius) noexcept;

    private:
        // The model's parameters A to I and its radiance scale per band, in lanes: the mie term's 1 + I^2 and 2 I
        struct Parameters
        {
            Float8 a, b, c, d, e, f, g, h, mieBase, mieTwiceI, scale;
        };

        std::array<Parameters, 2> blocks;
        Float sunElevation;
        Float sunTurbidity;
        std::array<double, HosekWilkieBands> groundAlbedo;
        Float4 sun;
        BandBlocks skyHorizontal;
        BandBlocks sunHorizontal;
        BandBlocks ground;
        Float groundLuminance;
        std::shared_ptr<const spectral::TabulatedSpectrum> sunLight;

        // The sky's radiance per band towards a direction above the horizon
        [[nodiscard]] BandBlocks skyRadiance(Float cosTheta, Float cosGamma) const noexcept;
    };
}
