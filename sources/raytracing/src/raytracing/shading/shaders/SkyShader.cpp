#include "raytracing/shading/shaders/SkyShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/sky/daylight_beyond.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/RGBUpsampling.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <shading/sampling.h>

#include <cmath>
#include <numbers>
#include <span>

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

        // The model's bands' wavelengths in two blocks of 8: 320 nm on, 40 nm apart (the lanes beyond the last band
        // unused)
        [[nodiscard]] Float8 bandWavelengths(const ASizeT block) noexcept
        {
            alignas(YMM_ALIGNMENT) std::array<Float, 8> wavelengths;
            for (auto lane = Zero<ASizeT>(); lane < wavelengths.size(); ++lane)
            {
                wavelengths[lane] = static_cast<Float>(320 + 40 * static_cast<int>(8 * block + lane));
            }
            return Float8(wavelengths.data());
        }

        // The bands' values of two blocks as the model takes them
        [[nodiscard]] std::array<double, sky::HosekWilkieBands> bandValues(const Float8& lower, const Float8& upper)
            noexcept
        {
            std::array<double, sky::HosekWilkieBands> albedo{};
            for (auto band = Zero<ASizeT>(); band < albedo.size(); ++band)
            {
                albedo[band] = static_cast<double>(band < 8 ? lower[band] : upper[band - 8]);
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

    std::array<double, sky::HosekWilkieBands> SkyShader::groundAlbedo(const Float4& rgb) noexcept
    {
        const auto reflectance = clamp(rgb, Zero<Float4>(), One<Float4>());
        const auto bandsOf = [&reflectance](const ASizeT block)
        {
            return spectral::rgbToReflectance(reflectance, spectral::upsamplingAt(bandWavelengths(block)));
        };
        return bandValues(bandsOf(0), bandsOf(1));
    }

    std::array<double, sky::HosekWilkieBands>
    SkyShader::groundAlbedo(const spectral::CumulativeSpectrum& reflectance) noexcept
    {
        const auto bandsOf = [&reflectance](const ASizeT block)
        {
            return clamp(
                reflectance.meanAt(bandWavelengths(block), static_cast<Float>(40)), Zero<Float8>(), One<Float8>()
            );
        };
        return bandValues(bandsOf(0), bandsOf(1));
    }

    SkyShader::SkyShader(
        std::shared_ptr<const sky::HosekWilkieSky> modelIn, std::shared_ptr<const EnvironmentSampler> directions,
        const Float elevation, const Float azimuth, const Float brightness
    )
        : EnvironmentLight(azimuthFrame(azimuth), brightness * exposure() * twilight(elevation)),
          model(std::move(modelIn)),
          elevationRadians(clamp(elevation, -Half<Float>() * Pi<Float>(), Half<Float>() * Pi<Float>())),
          azimuthRadians(azimuth)
    {
        setDirections(std::move(directions));
    }

    SkyShader::SkyShader(
        const Float elevation, const Float azimuth, const Float turbidity, const Float4& ground, const Float brightness
    )
        : SkyShader(elevation, azimuth, turbidity, groundAlbedo(ground), brightness)
    {
    }

    SkyShader::SkyShader(
        const Float elevation, const Float azimuth, const Float turbidity,
        const std::array<double, sky::HosekWilkieBands>& ground, const Float brightness
    )
        : SkyShader(
              std::make_shared<const sky::HosekWilkieSky>(elevation, turbidity, ground), nullptr, elevation, azimuth,
              brightness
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
        : SkyShader(shader.model, shader.getDirections(), elevation, azimuth, brightness)
    {
    }

    SkyShader::~SkyShader() = default;

    spectral::Spectrum SkyShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        const auto direction = toFrame(query.direction);
        const auto& context = query.spectralContext;
        const auto radiance = sky::HosekWilkieSky::spectrum(model->radiance(direction), context.wavelengths)
            * Float8(getBrightness());
        if (context.range.isVisible())
        {
            return spectral::Spectrum{radiance};
        }
        // to a sensor the light beyond the model's bands: the sky's, and below the horizon the ground's, most of which
        // is the sun's
        const auto beyond = y(direction) < Zero<Float>() && model->elevation() > Zero<Float>()
                                ? sky::sunBeyond(context.wavelengths)
                                : sky::skyBeyond(context.wavelengths);
        return spectral::Spectrum{radiance * beyond};
    }

    Float4 SkyShader::meanRGB() const noexcept
    {
        // the sky's and the ground's mean spectrum from directions picked by the brightness, its luminance the
        // sampler's, which has seen all of them
        constexpr ASizeT Samples = 1024;
        const auto& sampler = *getDirections();
        const auto offset = shading::sequenceOffset2D(Zero<UInt_32>());
        sky::HosekWilkieSky::BandBlocks bands{Zero<Float8>(), Zero<Float8>()};
        for (auto first = Zero<ASizeT>(); first < Samples; first += Float8::SIZE)
        {
            Float8 xiX, xiY, densities;
            shading::sequencePoints2D(offset, first, xiX, xiY);
            const auto sampled = sampler.sample(xiX, xiY, densities);
            const auto weights = select(densities > Zero<Float8>(), One<Float8>() / densities, Zero<Float8>());
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto radiance = model->radiance(convert<Float4>(aos(sampled, lane)));
                bands[0] += radiance[0] * Float8(weights[lane]);
                bands[1] += radiance[1] * Float8(weights[lane]);
            }
        }
        const auto luminance = sky::HosekWilkieSky::luminanceOf(bands);
        const auto scale = Float8(luminance > Zero<Float>() ? sampler.meanLuminance() / luminance : Zero<Float>());
        // the sun's irradiance facing it (its horizontal one per the sine of its elevation) spread over all directions
        const auto sine = std::sin(model->elevation());
        const auto sunShare = Float8(
            elevationRadians > Zero<Float>() ? One<Float>() / (sine * static_cast<Float>(4) * Pi<Float>())
                                             : Zero<Float>()
        );
        const auto& sunLight = model->sunIrradiance();
        alignas(YMM_ALIGNMENT) std::array<Float, 16> values;
        store(bands[0] * scale + sunLight[0] * sunShare, values.data());
        store(bands[1] * scale + sunLight[1] * sunShare, values.data() + 8);
        // held beyond the bands, as HosekWilkieSky::spectrum
        const auto mean = spectral::CumulativeSpectrum::measured(
            static_cast<Float>(320), static_cast<Float>(40),
            std::span<const Float>(values.data(), sky::HosekWilkieBands)
        );
        // (a spectrum beyond sRGB's gamut keeps no negative channel)
        return max(zeroW(spectral::xyzToDisplayRGB(mean.xyz()).value), Zero<Float4>()) * Float4(getBrightness());
    }

    bool SkyShader::shows(const Float elevation, const Float turbidity, const Float4& ground) const noexcept
    {
        return shows(elevation, turbidity, groundAlbedo(ground));
    }

    bool SkyShader::shows(
        const Float elevation, const Float turbidity, const std::array<double, sky::HosekWilkieBands>& ground
    ) const noexcept
    {
        const auto& sky = *model;
        return sky.elevation() == clamp(elevation, Zero<Float>(), Half<Float>() * Pi<Float>())
               && sky.turbidity() == clamp(turbidity, One<Float>(), static_cast<Float>(10)) && sky.albedo() == ground;
    }

    LightInfo SkyShader::sun() const noexcept
    {
        const auto up = elevationRadians >= Zero<Float>();
        LightInfo light;
        light.direction = azimuthFrame(azimuthRadians) * sunTowards(elevationRadians);
        light.setAngularRadius(static_cast<Float>(sky::HosekWilkieSky::SolarRadius));
        light.showsDisc = up;
        light.ofSky = true;
        light.kind = EmitterKind::Tabulated;
        light.spectrum = model->sunSpectrum();
        light.intensity = up ? getBrightness() : Zero<Float>();
        light.infrared = LightInfo::SunInfrared;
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

    Daylight SkyShader::daylightAt(
        const Float elevation, const Float azimuth, const Float turbidity,
        const std::array<double, sky::HosekWilkieBands>& ground, const Float brightness, const SpectralContext& context
    )
    {
        const auto shader = SkyShader(
            std::make_shared<const sky::HosekWilkieSky>(elevation, turbidity, ground), nullptr, elevation, azimuth,
            brightness
        );
        const auto& wavelengths = context.wavelengths;
        // the bands as `sample` takes them, beyond the visible too
        const auto spectrumOf = [&](const sky::HosekWilkieSky::BandBlocks& bands, const bool ofSun)
        {
            const auto radiance = sky::HosekWilkieSky::spectrum(bands, wavelengths) * Float8(shader.getBrightness());
            if (context.range.isVisible())
            {
                return spectral::Spectrum{radiance};
            }
            return spectral::Spectrum{
                radiance * (ofSun ? sky::sunBeyond(wavelengths) : sky::skyBeyond(wavelengths))
            };
        };
        const auto sun = shader.sun();
        Daylight daylight;
        daylight.sunDirection = sun.direction;
        daylight.sun = context.emittanceOf(sun);
        // The sky a + b y + c (the direction along the sun's side) that gives a surface facing up its irradiance,
        // upright ones on average theirs and the sun's side as much more than the other: sums over directions evenly
        // spread over the sky, in the model's frame
        constexpr auto Heights = 16;
        constexpr auto Azimuths = 48;
        const auto side = zeroW(shader.model->sunDirection() * (One<Float4>() - OneY<Float4>()));
        const auto sunSide = length3(side) > Epsilon<Float>() ? normalize3(side) : Zero<Float4>();
        auto upright = sky::HosekWilkieSky::BandBlocks{};
        auto lopsided = sky::HosekWilkieSky::BandBlocks{};
        for (auto height = 0; height < Heights; ++height)
        {
            const auto up = (static_cast<Float>(height) + Half<Float>()) / static_cast<Float>(Heights);
            const auto level = vectorization::sqrt(One<Float>() - up * up);
            for (auto step = 0; step < Azimuths; ++step)
            {
                const auto place = (static_cast<Float>(step) + Half<Float>()) / static_cast<Float>(Azimuths);
                const auto turn = Two<Float>() * Pi<Float>() * place;
                const auto direction = Float4(level * std::sin(turn), up, level * std::cos(turn), Zero<Float>());
                const auto radiance = shader.model->radiance(direction);
                const auto towardsSun = Float8(dot3(direction, sunSide));
                for (auto block = Zero<ASizeT>(); block < radiance.size(); ++block)
                {
                    upright[block] += radiance[block] * Float8(level);
                    lopsided[block] += radiance[block] * towardsSun;
                }
            }
        }
        const auto solidAngle = Two<Float>() * Pi<Float>() / static_cast<Float>(Heights * Azimuths);
        const auto facingUp = spectrumOf(shader.model->skyIrradiance(), false);
        const auto onWalls = spectrumOf(upright, false) * (solidAngle * ReciprocalPi<Float>());
        // the irradiances of a: pi and pi / 2, of b y: 2 pi / 3 and 2 / 3
        const auto ofHeight = Two<Float>() * Pi<Float>() / static_cast<Float>(3);
        daylight.skyY = (facingUp + onWalls * static_cast<Float>(-2))
            * (One<Float>() / (ofHeight - static_cast<Float>(4.0 / 3.0)));
        daylight.sky = (facingUp + daylight.skyY * -ofHeight) * ReciprocalPi<Float>();
        const auto ofSide = spectrumOf(lopsided, false) * (solidAngle / ofHeight);
        const auto inScene = normalize3(
            sun.direction * Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>())
                + Float4(Zero<Float>(), Zero<Float>(), -Epsilon<Float>(), Zero<Float>())
        );
        daylight.skyX = ofSide * x(inScene);
        daylight.skyZ = ofSide * z(inScene);
        daylight.ground =
            spectrumOf(shader.model->radiance(-OneY<Float4>()), shader.model->elevation() > Zero<Float>());
        return daylight;
    }

    const sky::HosekWilkieSky& SkyShader::getModel() const noexcept
    {
        return *model;
    }
}
