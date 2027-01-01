#include "raytracing/shading/sky/sunlight.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/SkyShader.h"
#include "raytracing/shading/sky/sky_direction.h"
#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/common/float_array.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <numbers>

namespace raytracer::sky
{
    namespace
    {
        constexpr auto First = 300;
        constexpr auto Step = 10;
        constexpr ASizeT Blocks = 11;

        // A block's wavelengths
        [[nodiscard]] Float8 wavelengthsOf(const ASizeT block) noexcept
        {
            alignas(YMM_ALIGNMENT) constexpr auto Lanes = floatArray({0, 1, 2, 3, 4, 5, 6, 7});
            const auto lanes = Float8(Lanes.data());
            return Float8(static_cast<Float>(First + Step * static_cast<int>(8 * block)))
                + Float8(static_cast<Float>(Step)) * lanes;
        }
    }

    Float skyExposure() noexcept
    {
        // The luminance of band values (HosekWilkieSky::luminanceOf: their mean weighed by y-bar) is their illuminance
        // per 683 lm / W and the integral of y-bar, which the context's colour matching functions give
        static const auto Scale = []
        {
            constexpr auto LuminousEfficacy = 683.002;
            constexpr auto Steps = 256;
            auto integral = 0.0;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto wavelengths = spectral::wavelengthsAt(
                    spectral::LAMBDA_MIN
                    + spectral::DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(Steps)
                );
                integral += static_cast<double>(horizontalSum(spectral::cmfAt(wavelengths).yBar));
            }
            integral *= static_cast<double>(spectral::DELTA_LAMBDA) / static_cast<double>(Steps);
            return static_cast<Float>(std::numbers::pi * LuminousEfficacy * integral / SkyShader::WhiteIlluminance);
        }();
        return Scale;
    }

    spectral::TabulatedSpectrum tabulatedLight(const std::function<Float8(const Float8&)>& lightAt)
    {
        std::vector<Float> values;
        values.reserve(Blocks * Float8::SIZE);
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto light = lightAt(wavelengthsOf(block));
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                values.push_back(light[lane]);
            }
        }
        return {static_cast<Float>(First), static_cast<Float>(Step), std::move(values)};
    }

    Float luminanceOf(const spectral::TabulatedSpectrum& light) noexcept
    {
        auto weighted = Zero<Float8>();
        auto yBars = Zero<Float8>();
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto wavelengths = wavelengthsOf(block);
            const auto yBar = spectral::cmfAt(wavelengths).yBar;
            weighted += light.at(wavelengths) * yBar;
            yBars += yBar;
        }
        return horizontalSum(weighted) / horizontalSum(yBars);
    }

    Float4 displayRGB(const spectral::TabulatedSpectrum& light)
    {
        const auto measured = spectral::CumulativeSpectrum::measured(light.first, light.step, light.values);
        return max(zeroW(spectral::xyzToDisplayRGB(measured.xyz()).value), Zero<Float4>());
    }

    Float8 sunlight(const Float8& wavelengths) noexcept
    {
        // Planck's radiance per metre of wavelength over the disc's solid angle
        static const auto Scale = []
        {
            constexpr auto Radius = 695700.0 / 149597870.7;
            return static_cast<Float>(std::numbers::pi * Radius * Radius * 1e-9) * skyExposure();
        }();
        return spectral::blackbody(SunKelvin, wavelengths) * Float8(Scale);
    }

    std::shared_ptr<const spectral::TabulatedSpectrum> perSunlightOf(const Float temperature, const Float size)
    {
        if (temperature == SunKelvin && size == One<Float>())
        {
            return nullptr;
        }
        return std::make_shared<const spectral::TabulatedSpectrum>(tabulatedLight(
            [&](const Float8& wavelengths)
            {
                return spectral::blackbody(temperature, wavelengths) / spectral::blackbody(SunKelvin, wavelengths)
                    * Float8(size * size);
            }
        ));
    }

    LightInfo lightWithoutAir(const SkyLight& light, const Float brightness)
    {
        LightInfo info;
        info.direction = skyDirection(light.elevation, light.azimuth);
        info.setAngularRadius(light.angularRadius);
        info.showsDisc = !light.isBody;
        info.drawnByBackground = light.isBody;
        info.discShown = light.uncovered;
        info.discDistance = light.distance;
        info.limbDarkened = true;
        info.ofSky = light.hasCourse;
        info.kind = EmitterKind::Tabulated;
        info.spectrum = std::make_shared<const spectral::TabulatedSpectrum>(tabulatedLight(
            [&](const Float8& wavelengths)
            {
                const auto sun = sunlight(wavelengths);
                return light.perSunlight ? sun * light.perSunlight->at(wavelengths) : sun;
            }
        ));
        info.intensity = brightness * light.uncovered;
        info.infrared = LightInfo::SunInfrared;
        return info;
    }
}
