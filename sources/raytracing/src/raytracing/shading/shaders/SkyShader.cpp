#include "raytracing/shading/shaders/SkyShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/sky/air_transmittance.h"
#include "raytracing/shading/sky/band_wavelengths.h"
#include "raytracing/shading/sky/daylight_beyond.h"
#include "raytracing/shading/sky/sky_direction.h"
#include "raytracing/shading/sky/sunlight.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/RGBUpsampling.h"

#include <shading/sampling.h>

#include <algorithm>
#include <cmath>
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

        using sky::bandWavelengths;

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

        // The sky's dimming below the horizon (radians): e per degree, about as twilight's light falls (by a factor of
        // 400 from 6 to 12 degrees below the horizon)
        [[nodiscard]] Float twilight(const Float elevation) noexcept
        {
            return elevation < Zero<Float>() ? std::exp(elevation * static_cast<Float>(180) / Pi<Float>())
                                             : One<Float>();
        }

        // A light's values per band per the Sun's, times the factor
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks bandsPerSunlight(const sky::SkyLight& light, const Float factor)
            noexcept
        {
            const auto bandsOf = [&](const ASizeT block)
            {
                return light.perSunlight ? light.perSunlight->at(bandWavelengths(block)) * Float8(factor)
                                         : Float8(factor);
            };
            return {bandsOf(0), bandsOf(1)};
        }

        // The Sun's light per band (or that of another spectrum per the Sun's) at the light's
        [[nodiscard]] spectral::TabulatedSpectrum
        filteredBy(const spectral::TabulatedSpectrum& sunlight, const spectral::TabulatedSpectrum& perSunlight)
        {
            auto light = sunlight;
            for (auto index = Zero<ASizeT>(); index < light.values.size(); ++index)
            {
                light.values[index] *= x1(perSunlight.at(Float8(light.first + light.step * static_cast<Float>(index))));
            }
            if (light.toSensors)
            {
                light.toSensors = std::make_shared<const spectral::TabulatedSpectrum>(
                    filteredBy(*light.toSensors, perSunlight)
                );
            }
            return light;
        }

        // The Sun at a place
        [[nodiscard]] sky::SkyLight sunAt(const Float elevation, const Float azimuth) noexcept
        {
            sky::SkyLight sun;
            sun.elevation = elevation;
            sun.azimuth = azimuth;
            sun.hasCourse = true;
            return sun;
        }

        // Whether the light is the Sun's alone, whose sky is the model's as it is
        [[nodiscard]] bool isPlain(const std::span<const sky::SkyLight> lights) noexcept
        {
            return lights.size() == One<ASizeT>() && !lights.front().perSunlight
                && lights.front().uncovered == One<Float>();
        }

        // How bright each light's sky is, roughly: 0 for those that count for less than a thousandth of the brightest
        [[nodiscard]] std::vector<Float> skyShares(const std::span<const sky::SkyLight> lights)
        {
            constexpr auto LeastShare = static_cast<Float>(1e-3);
            const auto sun = sky::tabulatedLight(sky::sunlight);
            std::vector<Float> shares;
            for (const auto& light : lights)
            {
                const auto luminance =
                    light.perSunlight ? sky::luminanceOf(filteredBy(sun, *light.perSunlight)) : sky::luminanceOf(sun);
                shares.push_back(
                    luminance * light.uncovered * twilight(light.elevation)
                    * max(std::sin(light.elevation), static_cast<Float>(0.01))
                );
            }
            const auto most = std::ranges::max(shares);
            for (auto& share : shares)
            {
                share = share > LeastShare * most ? share : Zero<Float>();
            }
            return shares;
        }

        // The brightness of the sky that the others' weights are per: of the light that twilight dims least, 0 where
        // none counts
        [[nodiscard]] Float leastDimming(const std::span<const sky::SkyLight> lights)
        {
            if (isPlain(lights))
            {
                return twilight(lights.front().elevation);
            }
            const auto shares = skyShares(lights);
            auto least = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
            {
                least = shares[index] > Zero<Float>() ? max(least, twilight(lights[index].elevation)) : least;
            }
            return least;
        }

        // Whether the model is the sky's of the elevation (below the horizon that at the horizon), turbidity and ground
        [[nodiscard]] bool isSkyOf(
            const sky::HosekWilkieSky& model, const Float elevation, const Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& ground
        ) noexcept
        {
            return model.elevation() == clamp(elevation, Zero<Float>(), Half<Float>() * Pi<Float>())
                && model.turbidity() == clamp(turbidity, One<Float>(), static_cast<Float>(10))
                && model.albedo() == ground;
        }

        // The sum of a function over directions evenly spread over the upper half of the sky, times their solid angle:
        // f(direction)
        template <typename T, typename Function>
        [[nodiscard]] T overSky(const Function& function) noexcept
        {
            constexpr auto Heights = 12;
            constexpr auto Azimuths = 24;
            auto sum = Zero<T>();
            for (auto height = 0; height < Heights; ++height)
            {
                const auto up = (static_cast<Float>(height) + Half<Float>()) / static_cast<Float>(Heights);
                const auto level = vectorization::sqrt(One<Float>() - up * up);
                for (auto step = 0; step < Azimuths; ++step)
                {
                    const auto place = static_cast<Float>(step) / static_cast<Float>(Azimuths);
                    const auto turn = Two<Float>() * Pi<Float>() * place;
                    sum += function(Float4(level * std::sin(turn), up, level * std::cos(turn), Zero<Float>()));
                }
            }
            return sum * T(Two<Float>() * Pi<Float>() / static_cast<Float>(Heights * Azimuths));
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
        const std::span<const sky::SkyLight> lights, const Float turbidity,
        const std::array<double, sky::HosekWilkieBands>& ground, const Float brightness,
        const SkyShader* const previous,
        const bool sampled
    )
        : EnvironmentLight(
              azimuthFrame(lights.front().azimuth), brightness * sky::skyExposure() * leastDimming(lights)
          ),
          skyLights(lights.begin(), lights.end()), sunlit(false), exposed(brightness * sky::skyExposure()),
          starsLight(false)
    {
        const auto plain = isPlain(lights);
        const auto shares = plain ? std::vector(One<ASizeT>(), One<Float>()) : skyShares(lights);
        const auto dimming = plain ? One<Float>() : leastDimming(lights);
        for (auto index = Zero<ASizeT>(); index < skyLights.size(); ++index)
        {
            auto& light = skyLights[index];
            light.elevation = clamp(light.elevation, -Half<Float>() * Pi<Float>(), Half<Float>() * Pi<Float>());
            const auto counts = shares[index] > Zero<Float>();
            lightsSky.push_back(counts);
            // (a light without a sky and below the horizon or a moon is dark: it needs no model)
            if (index > Zero<ASizeT>() && !counts && (light.isBody || light.elevation < Zero<Float>()))
            {
                models.push_back(models.front());
                continue;
            }
            const auto isIt = [&](const std::shared_ptr<const sky::HosekWilkieSky>& model)
            {
                return isSkyOf(*model, light.elevation, turbidity, ground);
            };
            const auto found = previous ? std::ranges::find_if(previous->models, isIt) : models.end();
            models.push_back(
                previous && found != previous->models.end()
                    ? *found
                    : std::make_shared<const sky::HosekWilkieSky>(light.elevation, turbidity, ground)
            );
            sunlit |= counts && models.back()->elevation() > Zero<Float>();
            if (!plain && counts)
            {
                sources.push_back(Source{
                    models.back(),
                    transpose(azimuthFrame(light.azimuth)) * azimuthFrame(skyLights.front().azimuth),
                    bandsPerSunlight(light, light.uncovered * twilight(light.elevation) / dimming)
                });
            }
        }
        if (!sampled)
        {
            return;
        }
        if (plain && previous && previous->sources.empty() && previous->models.front() == models.front()
            && previous->getDirections())
        {
            setDirections(previous->getDirections());
            return;
        }
        // the luminance in the sky's frame, unbrightened: smooth without the suns, so the coarsest grid does
        setDirections(
            std::make_shared<const EnvironmentSampler>(
                [this](const Float4& direction)
                {
                    return sources.empty() ? models.front()->luminance(direction)
                                           : sky::HosekWilkieSky::luminanceOf(radianceTowards(direction));
                }
            )
        );
    }

    SkyShader::SkyShader(
        const std::span<const sky::SkyLight> lights, const Float turbidity,
        const std::array<double, sky::HosekWilkieBands>& ground, const Float brightness, const SkyShader* const previous
    )
        : SkyShader(lights, turbidity, ground, brightness, previous, true)
    {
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
        : SkyShader(std::array{sunAt(elevation, azimuth)}, turbidity, ground, brightness, nullptr, true)
    {
    }

    SkyShader::SkyShader(const SkyShader& shader, const Float elevation, const Float azimuth, const Float brightness)
        : SkyShader(
              std::array{sunAt(elevation, azimuth)}, shader.getModel().turbidity(), shader.getModel().albedo(),
              brightness, &shader, true
          )
    {
    }

    SkyShader::~SkyShader() = default;

    void SkyShader::setHeavens(sky::Heavens behindTheAir) noexcept
    {
        // the least share of the sky's light that counts: by day the shadow rays to the sky don't look for stars
        constexpr auto LeastShare = static_cast<Float>(1e-4);
        heavens = std::move(behindTheAir);
        const auto& stars = heavens.getStars();
        starsLight = stars && stars->meanLuminance() > LeastShare * getBrightness() * getDirections()->meanLuminance();
    }

    const sky::Heavens& SkyShader::getHeavens() const noexcept
    {
        return heavens;
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::radianceTowards(const Float4& direction) const noexcept
    {
        if (sources.empty())
        {
            return models.front()->radiance(direction);
        }
        sky::HosekWilkieSky::BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
        for (const auto& source : sources)
        {
            const auto radiance = source.model->radiance(source.toItsFrame * direction);
            sum[0] += radiance[0] * source.weights[0];
            sum[1] += radiance[1] * source.weights[1];
        }
        return sum;
    }

    Float8 SkyShader::lightOfHeavens(const BackgroundQuery& query) const noexcept
    {
        const auto height = y(query.direction);
        return height < Zero<Float>() ? Zero<Float8>()
                                      : heavens.radiance(query)
                * sky::airTransmittance(height, getModel().turbidity(), query.spectralContext.wavelengths);
    }

    Float SkyShader::passesDiscs(const BackgroundQuery& query, const Float distance) const noexcept
    {
        return heavens.passes(query.direction, query.spread, distance);
    }

    Float SkyShader::starIrradiance(const Float4& normal) const noexcept
    {
        // the air's transmittance where the eye sees best
        const auto wavelengths = Float8(static_cast<Float>(555));
        return overSky<Float>(
            [&](const Float4& direction)
            {
                return heavens.getStars()->glowLuminance(direction) * max(dot3(direction, normal), Zero<Float>())
                    * x1(sky::airTransmittance(y(direction), getModel().turbidity(), wavelengths));
            }
        );
    }

    Float4 SkyShader::meanStarRGB() const noexcept
    {
        // (the air's transmittance at the middles of red, green and blue)
        const auto wavelengths = Float8(
            Float4(static_cast<Float>(610), static_cast<Float>(550), static_cast<Float>(465), static_cast<Float>(550))
        );
        const auto passed = overSky<Float4>(
            [&](const Float4& direction)
            {
                return Float4(heavens.getStars()->glowLuminance(direction))
                    * lowerHalf(sky::airTransmittance(y(direction), getModel().turbidity(), wavelengths));
            }
        );
        const auto mean = heavens.getStars()->meanLuminance();
        return mean > Zero<Float>()
                   ? heavens.getStars()->meanRGB() * passed / Float4(static_cast<Float>(4) * Pi<Float>() * mean)
                   : Zero<Float4>();
    }

    bool SkyShader::samplesImage() const noexcept
    {
        return !heavens.empty();
    }

    bool SkyShader::showsPoints() const noexcept
    {
        return !heavens.empty();
    }

    spectral::Spectrum SkyShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        const auto direction = toFrame(query.direction);
        const auto& context = query.spectralContext;
        const auto radiance = sky::HosekWilkieSky::spectrum(radianceTowards(direction), context.wavelengths)
            * Float8(getBrightness());
        const auto ofHeavens = behindTheAir(query);
        if (context.range.isVisible())
        {
            return spectral::Spectrum{radiance + ofHeavens};
        }
        // to a sensor the light beyond the model's bands: the sky's, and below the horizon the ground's, most of which
        // is the sun's
        const auto beyond = y(direction) < Zero<Float>() && sunlit
                                ? sky::sunBeyond(context.wavelengths)
                                : sky::skyBeyond(context.wavelengths);
        return spectral::Spectrum{radiance * beyond + ofHeavens};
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
                const auto radiance = radianceTowards(convert<Float4>(aos(sampled, lane)));
                bands[0] += radiance[0] * Float8(weights[lane]);
                bands[1] += radiance[1] * Float8(weights[lane]);
            }
        }
        const auto luminance = sky::HosekWilkieSky::luminanceOf(bands);
        const auto scale = Float8(luminance > Zero<Float>() ? sampler.meanLuminance() / luminance : Zero<Float>());
        bands = {bands[0] * scale, bands[1] * scale};
        // the suns' irradiance facing them (the horizontal one per the sine of the elevation) spread over all
        // directions (while one stands above the horizon, no twilight dims the brightness)
        const auto plain = sources.empty();
        for (auto index = Zero<ASizeT>(); index < (plain ? One<ASizeT>() : sources.size()); ++index)
        {
            const auto& itsModel = plain ? getModel() : *sources[index].model;
            if (itsModel.elevation() > Zero<Float>())
            {
                const auto sine = std::sin(itsModel.elevation());
                const auto sunShare = Float8(One<Float>() / (sine * static_cast<Float>(4) * Pi<Float>()));
                const auto& sunLight = itsModel.sunIrradiance();
                bands[0] += plain ? sunLight[0] * sunShare : sunLight[0] * sources[index].weights[0] * sunShare;
                bands[1] += plain ? sunLight[1] * sunShare : sunLight[1] * sources[index].weights[1] * sunShare;
            }
        }
        const auto ofSky = displayRGB(bands) * Float4(getBrightness());
        return heavens.getStars() ? ofSky + meanStarRGB() : ofSky;
    }

    bool SkyShader::shows(const Float elevation, const Float turbidity, const Float4& ground) const noexcept
    {
        return shows(elevation, turbidity, groundAlbedo(ground));
    }

    bool SkyShader::shows(
        const Float elevation, const Float turbidity, const std::array<double, sky::HosekWilkieBands>& ground
    ) const noexcept
    {
        return sources.empty() && isSkyOf(getModel(), elevation, turbidity, ground);
    }

    LightInfo SkyShader::directionalLight(const ASizeT index) const
    {
        const auto& skyLight = skyLights[index];
        const auto up = skyLight.elevation >= Zero<Float>();
        // a moon that lights no sky lights nothing else either: no shadow ray looks for it
        const auto lights = up && (!skyLight.isBody || lightsSky[index]);
        LightInfo light;
        light.direction = sky::skyDirection(skyLight.elevation, skyLight.azimuth);
        light.setAngularRadius(skyLight.angularRadius);
        light.showsDisc = up && !skyLight.isBody;
        light.drawnByBackground = skyLight.isBody;
        light.discShown = skyLight.uncovered;
        light.discDistance = skyLight.distance;
        light.ofSky = skyLight.hasCourse;
        light.kind = EmitterKind::Tabulated;
        light.spectrum = skyLight.perSunlight ? std::make_shared<const spectral::TabulatedSpectrum>(
                                                    filteredBy(*models[index]->sunSpectrum(), *skyLight.perSunlight)
                                                )
                                              : models[index]->sunSpectrum();
        light.intensity = lights ? exposed * skyLight.uncovered : Zero<Float>();
        light.infrared = LightInfo::SunInfrared;
        return light;
    }

    LightInfo SkyShader::sun() const
    {
        return directionalLight(Zero<ASizeT>());
    }

    std::vector<LightInfo> SkyShader::directionalLights() const
    {
        std::vector<LightInfo> lights;
        lights.reserve(skyLights.size());
        for (auto index = Zero<ASizeT>(); index < skyLights.size(); ++index)
        {
            lights.push_back(directionalLight(index));
        }
        return lights;
    }

    Float SkyShader::daylight(const Float4& normal) const noexcept
    {
        auto sum = irradiance(normal);
        // the suns' luminance facing them: the horizontal irradiance per the sine of the elevation
        const auto plain = sources.empty();
        for (auto index = Zero<ASizeT>(); index < (plain ? One<ASizeT>() : sources.size()); ++index)
        {
            const auto& itsModel = plain ? getModel() : *sources[index].model;
            const auto toItsFrame =
                plain ? transpose(azimuthFrame(skyLights.front().azimuth))
                      : sources[index].toItsFrame * transpose(azimuthFrame(skyLights.front().azimuth));
            const auto cosine = dot3(toItsFrame * normal, itsModel.sunDirection());
            const auto sine = std::sin(itsModel.elevation());
            if (sine > Zero<Float>() && cosine > Zero<Float>())
            {
                const auto& sun = itsModel.sunIrradiance();
                const auto luminance =
                    plain ? sky::HosekWilkieSky::luminanceOf(sun)
                          : sky::HosekWilkieSky::luminanceOf(
                                {sun[0] * sources[index].weights[0], sun[1] * sources[index].weights[1]}
                            );
                sum += getBrightness() * luminance / sine * cosine;
            }
        }
        return heavens.getStars() ? sum + starIrradiance(normal) : sum;
    }

    std::pair<Daylight, DaylightSun> SkyShader::daylightAt(
        const sky::SkyLight& sunIn, const Float turbidity, const std::array<double, sky::HosekWilkieBands>& ground,
        const Float brightness, const SpectralContext& context
    )
    {
        // (the Sun's sky, whose spectra take what this sun has per the Sun's light)
        const auto shader = SkyShader(
            std::array{sunAt(sunIn.elevation, sunIn.azimuth)}, turbidity, ground, brightness, nullptr, false
        );
        const auto& model = shader.models.front();
        const auto& wavelengths = context.wavelengths;
        // the bands as `sample` takes them, beyond the visible too
        const auto spectrumOf = [&](const sky::HosekWilkieSky::BandBlocks& bands, const bool ofSun)
        {
            auto radiance = sky::HosekWilkieSky::spectrum(bands, wavelengths)
                * Float8(shader.getBrightness() * sunIn.uncovered);
            if (sunIn.perSunlight)
            {
                radiance *= sunIn.perSunlight->at(wavelengths);
            }
            if (context.range.isVisible())
            {
                return spectral::Spectrum{radiance};
            }
            return spectral::Spectrum{
                radiance * (ofSun ? sky::sunBeyond(wavelengths) : sky::skyBeyond(wavelengths))
            };
        };
        auto sun = shader.sun();
        if (sunIn.perSunlight)
        {
            sun.spectrum =
                std::make_shared<const spectral::TabulatedSpectrum>(filteredBy(*sun.spectrum, *sunIn.perSunlight));
        }
        Daylight daylight;
        const auto itself = DaylightSun{sun.direction, context.emittanceOf(sun) * sunIn.uncovered};
        // The sky a + b y + c (the direction along the sun's side) that gives a surface facing up its irradiance,
        // upright ones on average theirs and the sun's side as much more than the other: sums over directions evenly
        // spread over the sky, in the model's frame
        constexpr auto Heights = 16;
        constexpr auto Azimuths = 48;
        const auto side = zeroW(model->sunDirection() * (One<Float4>() - OneY<Float4>()));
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
                const auto radiance = model->radiance(direction);
                const auto towardsSun = Float8(dot3(direction, sunSide));
                for (auto block = Zero<ASizeT>(); block < radiance.size(); ++block)
                {
                    upright[block] += radiance[block] * Float8(level);
                    lopsided[block] += radiance[block] * towardsSun;
                }
            }
        }
        const auto solidAngle = Two<Float>() * Pi<Float>() / static_cast<Float>(Heights * Azimuths);
        const auto facingUp = spectrumOf(model->skyIrradiance(), false);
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
            spectrumOf(model->radiance(-OneY<Float4>()), model->elevation() > Zero<Float>());
        return {daylight, itself};
    }

    const sky::HosekWilkieSky& SkyShader::getModel() const noexcept
    {
        return *models.front();
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::clearSky(const Float4& direction) const noexcept
    {
        const auto radiance = radianceTowards(toFrame(direction));
        const auto factor = Float8(getBrightness());
        return {radiance[0] * factor, radiance[1] * factor};
    }

    Float8 SkyShader::behindTheAir(const BackgroundQuery& query) const noexcept
    {
        // (a branch: few skies have stars and moons)
        return !heavens.empty() && (starsLight || !query.gathersLight) ? lightOfHeavens(query) : Zero<Float8>();
    }

    std::span<const sky::SkyLight> SkyShader::getLights() const noexcept
    {
        return skyLights;
    }

    Float SkyShader::getExposure() const noexcept
    {
        return exposed;
    }

    bool SkyShader::isSunlit() const noexcept
    {
        return sunlit;
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::skyIrradiance() const noexcept
    {
        const auto factor = Float8(getBrightness());
        if (sources.empty())
        {
            const auto& bands = models.front()->skyIrradiance();
            return {bands[0] * factor, bands[1] * factor};
        }
        sky::HosekWilkieSky::BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
        for (const auto& source : sources)
        {
            const auto& bands = source.model->skyIrradiance();
            sum[0] += bands[0] * source.weights[0] * factor;
            sum[1] += bands[1] * source.weights[1] * factor;
        }
        return sum;
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::sunlightFacing(const ASizeT index) const noexcept
    {
        // (the light's elevation too: its model is that of the sun at the horizon below it)
        const auto& itsModel = *models[index];
        if (!lightsSky[index] || !(skyLights[index].elevation > Zero<Float>()))
        {
            return {Zero<Float8>(), Zero<Float8>()};
        }
        // the horizontal irradiance per the sine of the elevation
        const auto& bands = itsModel.sunIrradiance();
        const auto facing = Float8(getBrightness() / std::sin(itsModel.elevation()));
        if (sources.empty())
        {
            return {bands[0] * facing, bands[1] * facing};
        }
        const auto source = static_cast<ASizeT>(
            std::count(lightsSky.begin(), lightsSky.begin() + static_cast<std::ptrdiff_t>(index), true)
        );
        const auto& weights = sources[source].weights;
        return {bands[0] * weights[0] * facing, bands[1] * weights[1] * facing};
    }

    Float SkyShader::starlight(const Float4& normal) const noexcept
    {
        return heavens.getStars() ? starIrradiance(normal) : Zero<Float>();
    }

    Float4 SkyShader::meanStarlight() const noexcept
    {
        return heavens.getStars() ? meanStarRGB() : Zero<Float4>();
    }

    Float4 SkyShader::displayRGB(const sky::HosekWilkieSky::BandBlocks& bands) noexcept
    {
        alignas(YMM_ALIGNMENT) std::array<Float, 16> values;
        store(bands[0], values.data());
        store(bands[1], values.data() + 8);
        // held beyond the bands, as HosekWilkieSky::spectrum
        const auto spectrum = spectral::CumulativeSpectrum::measured(
            static_cast<Float>(320), static_cast<Float>(40),
            std::span<const Float>(values.data(), sky::HosekWilkieBands)
        );
        // (a spectrum beyond sRGB's gamut keeps no negative channel)
        return max(zeroW(spectral::xyzToDisplayRGB(spectrum.xyz()).value), Zero<Float4>());
    }
}
