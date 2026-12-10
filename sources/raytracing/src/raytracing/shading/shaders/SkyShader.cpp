#include "raytracing/shading/shaders/SkyShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/smits.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        // The frame's axes turned about the vertical by the azimuth (radians), its columns: -z goes to
        // (sin a, 0, -cos a)
        [[nodiscard]] MFloat4x4 azimuthFrame(const Float azimuth) noexcept
        {
            const auto sine = std::sin(azimuth);
            const auto cosine = std::cos(azimuth);
            return MFloat4x4(
                Float4(cosine, Zero<Float>(), -sine, Zero<Float>()), OneY<Float4>(),
                Float4(sine, Zero<Float>(), cosine, Zero<Float>()), OneW<Float4>()
            );
        }

        // The ground's albedo per band from its linear sRGB, a reflectance spectrum (Smits) at the bands' wavelengths
        [[nodiscard]] std::array<double, sky::HosekWilkieBands> bandAlbedo(const Float4& rgb) noexcept
        {
            const auto reflectance = clamp(rgb, Zero<Float4>(), One<Float4>());
            // 320 nm on, 40 nm apart (the lanes beyond the last band unused)
            alignas(YMM_ALIGNMENT) std::array<Float, 16> wavelengths;
            for (auto lane = Zero<ASizeT>(); lane < wavelengths.size(); ++lane)
            {
                wavelengths[lane] = static_cast<Float>(320 + 40 * static_cast<int>(lane));
            }
            alignas(YMM_ALIGNMENT) std::array<Float, 16> bands;
            for (auto block = Zero<ASizeT>(); block < 2; ++block)
            {
                const auto basis = spectral::smitsBasisAt(Float8(wavelengths.data() + 8 * block));
                store(spectral::rgbToReflectance(reflectance, basis), bands.data() + 8 * block);
            }
            std::array<double, sky::HosekWilkieBands> albedo{};
            for (auto band = Zero<ASizeT>(); band < albedo.size(); ++band)
            {
                albedo[band] = static_cast<double>(bands[band]);
            }
            return albedo;
        }

        // The factor of the model's radiances that shows a white surface facing up white (its luminance pi) under
        // WhiteIlluminance: the luminance of band values (luminanceOf: their mean weighed by y-bar) is their
        // illuminance per 683 lm / W and the integral of y-bar, which the context's colour matching functions give
        [[nodiscard]] Float exposure() noexcept
        {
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
                return static_cast<Float>(
                    std::numbers::pi * LuminousEfficacy * integral / SkyShader::WhiteIlluminance
                );
            }();
            return Scale;
        }

        // The sky's dimming below the horizon (radians): e per degree, about as twilight's light falls (by a factor of
        // 400 from 6 to 12 degrees below the horizon)
        [[nodiscard]] Float twilight(const Float elevation) noexcept
        {
            return elevation < Zero<Float>() ? std::exp(elevation * static_cast<Float>(180) / Pi<Float>())
                                             : One<Float>();
        }

        // The unit direction towards the sun at an elevation (radians) in the sky's frame (azimuth 0: towards -z)
        [[nodiscard]] Float4 sunTowards(const Float elevation) noexcept
        {
            return Float4(Zero<Float>(), std::sin(elevation), -std::cos(elevation), Zero<Float>());
        }
    }

    SkyShader::SkyShader(
        std::shared_ptr<const sky::HosekWilkieSky> modelIn, std::shared_ptr<const EnvironmentSampler> directions,
        const Float4& groundColorIn, const Float elevation, const Float azimuth, const Float brightness
    )
        : EnvironmentLight(azimuthFrame(azimuth), brightness * exposure() * twilight(elevation)),
          model(std::move(modelIn)), groundColor(groundColorIn),
          elevationRadians(clamp(elevation, -Half<Float>() * Pi<Float>(), Half<Float>() * Pi<Float>())),
          azimuthRadians(azimuth), userBrightness(brightness)
    {
        setDirections(std::move(directions));
    }

    SkyShader::SkyShader(
        const Float elevation, const Float azimuth, const Float turbidity, const Float4& groundAlbedo,
        const Float brightness
    )
        : SkyShader(
              std::make_shared<const sky::HosekWilkieSky>(elevation, turbidity, bandAlbedo(groundAlbedo)), nullptr,
              groundAlbedo, elevation, azimuth, brightness
          )
    {
        // the luminance in the sky's frame, unbrightened: smooth without the sun, so the coarsest grid does
        setDirections(
            std::make_shared<const EnvironmentSampler>(
                [sky = model](const Float4& direction)
                {
                    return sky->luminance(direction);
                }
            )
        );
    }

    SkyShader::SkyShader(const SkyShader& shader, const Float elevation, const Float azimuth, const Float brightness)
        : SkyShader(shader.model, shader.getDirections(), shader.groundColor, elevation, azimuth, brightness)
    {
    }

    SkyShader::~SkyShader() = default;

    spectral::Spectrum SkyShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        const auto bands = model->radiance(toFrame(query.direction));
        return spectral::Spectrum{
            sky::HosekWilkieSky::spectrum(bands, query.spectralContext.wavelengths) * Float8(getBrightness())
        };
    }

    bool SkyShader::shows(const Float elevation, const Float turbidity, const Float4& groundAlbedo) const noexcept
    {
        const auto& sky = *model;
        return sky.elevation() == clamp(elevation, Zero<Float>(), Half<Float>() * Pi<Float>())
               && sky.turbidity() == clamp(turbidity, One<Float>(), static_cast<Float>(10))
               && allTrue3(groundColor == groundAlbedo);
    }

    LightInfo SkyShader::sun() const noexcept
    {
        const auto up = elevationRadians >= Zero<Float>();
        LightInfo light;
        light.direction = azimuthFrame(azimuthRadians) * sunTowards(elevationRadians);
        light.setAngularRadius(static_cast<Float>(sky::HosekWilkieSky::SolarRadius));
        light.showsDisc = up;
        light.kind = EmitterKind::Tabulated;
        light.spectrum = model->sunSpectrum();
        light.intensity = up ? getBrightness() : Zero<Float>();
        return light;
    }

    Float SkyShader::daylight(const Float4& normal) const noexcept
    {
        // the sun's luminance facing it: its horizontal irradiance per the sine of its elevation
        const auto sunCosine = dot3(normal, azimuthFrame(azimuthRadians) * model->sunDirection());
        const auto& sun = model->sunIrradiance();
        const auto sine = std::sin(model->elevation());
        const auto sunLight = sine > Zero<Float>() && sunCosine > Zero<Float>()
                                  ? sky::HosekWilkieSky::luminanceOf(sun) / sine * sunCosine
                                  : Zero<Float>();
        return irradiance(normal) + getBrightness() * sunLight;
    }

    const sky::HosekWilkieSky& SkyShader::getModel() const noexcept
    {
        return *model;
    }
}
