#include "raytracing/shading/shaders/SkyShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/sky/air_transmittance.h"
#include "raytracing/shading/sky/airglow.h"
#include "raytracing/shading/sky/band_wavelengths.h"
#include "raytracing/shading/sky/daylight_beyond.h"
#include "raytracing/shading/sky/sky_direction.h"
#include "raytracing/shading/sky/sunlight.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/RGBUpsampling.h"

#include <shading/henyey_greenstein.h>
#include <shading/sampling.h>

#include <algorithm>
#include <cmath>
#include <functional>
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

        using sky::bandWavelengths;

        // The bands' wavelengths, the lanes beyond the last band as it
        [[nodiscard]] Float8 heldWavelengths(const ASizeT block) noexcept
        {
            return min(bandWavelengths(block), Float8(static_cast<Float>(720)));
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

        // The sky's dimming below the horizon (radians), roughly: e per degree, about as twilight's light falls (by a
        // factor of 400 from 6 to 12 degrees below the horizon; sky::Twilight has it by direction and band). It scales
        // the shader's brightness and tells which of several lights count
        [[nodiscard]] Float twilight(const Float elevation) noexcept
        {
            return elevation < Zero<Float>()
                       ? std::exp(max(elevation, -sky::Twilight::Deepest) * static_cast<Float>(180) / Pi<Float>())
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

        // Whether the light is the Sun's alone above the horizon, whose sky is the model's as it is
        [[nodiscard]] bool isPlain(const std::span<const sky::SkyLight> lights) noexcept
        {
            return lights.size() == One<ASizeT>() && !lights.front().perSunlight
                && lights.front().uncovered == One<Float>() && !(lights.front().elevation < Zero<Float>());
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
                return One<Float>();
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

        // The same of what depends on the height above the horizon (its sine) alone: f(height)
        template <typename T, typename Function>
        [[nodiscard]] T overHeights(const Function& function) noexcept
        {
            constexpr auto Heights = 32;
            auto sum = Zero<T>();
            for (auto height = 0; height < Heights; ++height)
            {
                sum += function((static_cast<Float>(height) + Half<Float>()) / static_cast<Float>(Heights));
            }
            return sum * T(Two<Float>() * Pi<Float>() / static_cast<Float>(Heights));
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
          starsLight(false), airglow(Zero<Float>()), aroundAtNight{Zero<Float8>(), Zero<Float8>()},
          belowAtNight{Zero<Float8>(), Zero<Float8>()}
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
                // (dimmed is the brightness: what the twilight takes is in its factors)
                auto dusk = std::shared_ptr<const sky::Twilight>();
                if (light.elevation < Zero<Float>())
                {
                    const auto depression = min(-light.elevation, sky::Twilight::Deepest);
                    const auto isDusk = [&](const Source& source)
                    {
                        return source.twilight && source.model == models.back()
                            && source.twilight->depression() == depression;
                    };
                    const auto known = previous ? std::ranges::find_if(previous->sources, isDusk) : sources.end();
                    dusk = previous && known != previous->sources.end()
                               ? known->twilight
                               : std::make_shared<const sky::Twilight>(depression, *models.back());
                }
                sources.push_back(Source{
                    models.back(),
                    transpose(azimuthFrame(light.azimuth)) * azimuthFrame(skyLights.front().azimuth),
                    bandsPerSunlight(light, light.uncovered / dimming), std::move(dusk)
                });
            }
        }
        for (auto block = Zero<ASizeT>(); block < air.size(); ++block)
        {
            air[block] = sky::AirDepth::of(models.front()->turbidity(), heldWavelengths(block));
        }
        if (!sampled)
        {
            return;
        }
        for (const auto& light : skyLights)
        {
            // (sunlight has a sky's scale: what is left is how bright the sky is set)
            const auto bandsOf = [&](const ASizeT block)
            {
                const auto wavelengths = heldWavelengths(block);
                const auto bands = sky::sunlight(wavelengths) * Float8(brightness * light.uncovered);
                return light.perSunlight ? bands * light.perSunlight->at(wavelengths) : bands;
            };
            const auto bands = sky::HosekWilkieSky::BandBlocks{bandsOf(0), bandsOf(1)};
            if (sky::HosekWilkieSky::luminanceOf(bands) > Zero<Float>())
            {
                outside.push_back(sky::CloudLight{
                    sky::skyDirection(light.elevation, light.azimuth), std::sin(light.angularRadius), bands
                });
            }
        }
        std::ranges::stable_sort(
            outside, std::ranges::greater{},
            [](const sky::CloudLight& light) { return sky::HosekWilkieSky::luminanceOf(light.light); }
        );
        measureAround();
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

    void SkyShader::setNight(sky::Heavens behindTheAir, const Float airglowBrightness)
    {
        // the least share of the sky's light that counts: by day the shadow rays to the sky don't look for stars
        constexpr auto LeastShare = static_cast<Float>(1e-4);
        heavens = std::move(behindTheAir);
        const auto& stars = heavens.getStars();
        const auto least = LeastShare * getBrightness() * getDirections()->meanLuminance();
        const auto turbidity = getModel().turbidity();
        starsLight = stars && stars->meanLuminance() > least;
        const auto glows = airglowBrightness * sky::airglowLuminance(One<Float>(), turbidity) > least;
        airglow = glows ? airglowBrightness : Zero<Float>();
        airglowLayer = glows ? std::make_shared<const spectral::TabulatedSpectrum>(sky::tabulatedLight(
                                   [&](const Float8& wavelengths)
                                   {
                                       return sky::airglowLayer(turbidity, wavelengths) * Float8(airglowBrightness);
                                   }
                               ))
                             : nullptr;
        groundAtNight = nullptr;
        aroundAtNight = belowAtNight = {Zero<Float8>(), Zero<Float8>()};
        measureAround();
        if ((!starsLight && !glows) || !(getBrightness() > Zero<Float>()))
        {
            return;
        }

        // the ground reflects them, the stars' light in the Sun's colour
        const auto sunIlluminance = sky::luminanceOf(sky::tabulatedLight(sky::sunlight));
        const auto ofStars = starsLight ? starIrradiance(OneY<Float4>()) / sunIlluminance : Zero<Float>();
        const auto albedos = getModel().albedo();
        alignas(YMM_ALIGNMENT) std::array<Float, 16> held{};
        for (auto index = Zero<ASizeT>(); index < held.size(); ++index)
        {
            held[index] = static_cast<Float>(albedos[min(index, albedos.size() - One<ASizeT>())]);
        }
        const auto albedo = sky::HosekWilkieSky::BandBlocks{Float8(held.data()), Float8(held.data() + Float8::SIZE)};
        // (the irradiance per pi: what a white ground would have)
        const auto onGround = [&](const Float8& wavelengths)
        {
            auto irradiance = sky::sunlight(wavelengths) * Float8(ofStars);
            if (glows)
            {
                irradiance += overHeights<Float8>(
                    [&](const Float height) { return sky::airglow(height, turbidity, wavelengths) * Float8(height); }
                ) * Float8(airglow);
            }
            return irradiance * Float8(ReciprocalPi<Float>());
        };
        groundAtNight = std::make_shared<const spectral::TabulatedSpectrum>(sky::tabulatedLight(
            [&](const Float8& wavelengths)
            {
                return onGround(wavelengths) * sky::HosekWilkieSky::spectrum(albedo, wavelengths);
            }
        ));
        for (auto block = Zero<ASizeT>(); block < aroundAtNight.size(); ++block)
        {
            aroundAtNight[block] = onGround(heldWavelengths(block));
            belowAtNight[block] = aroundAtNight[block] * albedo[block];
        }
        measureAround();

        // the shadow rays look for them too
        setDirections(
            std::make_shared<const EnvironmentSampler>(
                [this, perBrightness = One<Float>() / getBrightness(),
                 toWorld = azimuthFrame(skyLights.front().azimuth)](const Float4& direction)
                {
                    return sky::HosekWilkieSky::luminanceOf(radianceTowards(direction))
                        + nightLuminance(toWorld * direction) * perBrightness;
                }
            )
        );
    }

    void SkyShader::measureAround() noexcept
    {
        const auto fromAbove = skyIrradiance();
        const auto fromBelow = clearSky(-OneY<Float4>());
        for (auto block = Zero<ASizeT>(); block < around.size(); ++block)
        {
            around[block] = (fromAbove[block] * Float8(ReciprocalPi<Float>()) + aroundAtNight[block]
                + fromBelow[block] + belowAtNight[block]) * Half<Float8>();
        }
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
            const auto itsDirection = source.toItsFrame * direction;
            auto radiance = source.model->radiance(itsDirection);
            // (a branch: by day there is none)
            if (source.twilight)
            {
                const auto left = y(itsDirection) < Zero<Float>() ? source.twilight->ofGround()
                                                                  : source.twilight->above(itsDirection);
                radiance = {radiance[0] * left[0], radiance[1] * left[1]};
            }
            sum[0] += radiance[0] * source.weights[0];
            sum[1] += radiance[1] * source.weights[1];
        }
        return sum;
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
        // (a branch: what gathers light takes the ground's sky, and most rays start near it)
        const auto high = !query.gathersLight && y(query.from) > Zero<Float>();
        const auto radiance =
            high ? sky::HosekWilkieSky::spectrum(
                       clearSky(sky::AirPath(query.direction, query.from)), context.wavelengths
                   )
                 : sky::HosekWilkieSky::spectrum(radianceTowards(direction), context.wavelengths)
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
        // (at night the sampler's has the stars' and the airglow's, too)
        const auto scale = groundAtNight
                               ? Float8(One<Float>() / static_cast<Float>(Samples * 4) * ReciprocalPi<Float>())
                               : Float8(
                                   luminance > Zero<Float>() ? sampler.meanLuminance() / luminance : Zero<Float>()
                               );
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
        return heavens.getStars() || airglow > Zero<Float>() ? ofSky + meanStarlight() : ofSky;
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
        light.limbDarkened = true;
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
        // (at night the sampler, whose irradiance it is, has the stars and the airglow that count)
        return groundAtNight ? sum : sum + starlight(normal);
    }

    std::pair<Daylight, DaylightSun> SkyShader::daylightAt(
        const sky::SkyLight& sunIn, const Float turbidity, const std::array<double, sky::HosekWilkieBands>& ground,
        const Float brightness, const SpectralContext& context
    )
    {
        // astronomical twilight's end: the sun warms nothing any more
        constexpr auto Night = static_cast<Float>(-18.0 * std::numbers::pi / 180.0);
        if (sunIn.elevation < Night)
        {
            return {Daylight{}, DaylightSun{sky::skyDirection(sunIn.elevation, sunIn.azimuth)}};
        }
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
                const auto radiance = shader.radianceTowards(direction);
                const auto towardsSun = Float8(dot3(direction, sunSide));
                for (auto block = Zero<ASizeT>(); block < radiance.size(); ++block)
                {
                    upright[block] += radiance[block] * Float8(level);
                    lopsided[block] += radiance[block] * towardsSun;
                }
            }
        }
        const auto solidAngle = Two<Float>() * Pi<Float>() / static_cast<Float>(Heights * Azimuths);
        auto onGround = model->skyIrradiance();
        for (const auto& source : shader.sources)
        {
            // (one below the horizon: the twilight's share)
            const auto& left = source.twilight->ofGround();
            onGround = {onGround[0] * source.weights[0] * left[0], onGround[1] * source.weights[1] * left[1]};
        }
        const auto facingUp = spectrumOf(onGround, false);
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
            spectrumOf(shader.radianceTowards(-OneY<Float4>()), model->elevation() > Zero<Float>());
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

    // The direction just above the level over a unit direction, whose sky the air far off before the ground has
    [[nodiscard]] static Float4 levelOver(const Float4& direction) noexcept
    {
        // (a little above it: the model has the ground's light from the level on)
        constexpr auto Least = static_cast<Float>(1e-3);
        const auto level = blend<false, true, false, true>(direction, Zero<Float4>());
        const auto squared = dot3(level, level);
        const auto along = squared > Zero<Float>() ? level / Float4(vectorization::sqrt(squared)) : OneX<Float4>();
        return normalize3(along + OneY<Float4>() * Float4(Least));
    }

    const std::array<sky::AirDepth, 2>& SkyShader::getAir() const noexcept
    {
        return air;
    }

    const std::vector<sky::CloudLight>& SkyShader::lightsOutside() const noexcept
    {
        return outside;
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::airLight(const sky::AirPath& path) const noexcept
    {
        return y(path.direction()) < Zero<Float>() ? lightOfAir(path, {Zero<Float8>(), Zero<Float8>()})
                                                   : clearSky(path.direction());
    }

    sky::HosekWilkieSky::BandBlocks
    SkyShader::lightOfAir(const sky::AirPath& path, const sky::HosekWilkieSky::BandBlocks& atNight) const noexcept
    {
        // how far (m) the air is lit as it is near the start, about
        constexpr auto Alike = static_cast<Float>(50000);
        // how far below the level (the sine) a way has left the horizon's light
        constexpr auto BelowTheHorizon = static_cast<Float>(0.1);
        // how far forward haze scatters light on average (its cosine)
        constexpr auto MeanCosine = static_cast<Float>(0.7);
        const auto& direction = path.direction();
        auto ofHorizon = clearSky(levelOver(direction));
        ofHorizon = {ofHorizon[0] + atNight[0], ofHorizon[1] + atNight[1]};
        if (!(path.length() < sky::AirPath::Never))
        {
            return ofHorizon;
        }
        // (single scattering, by the air half way down)
        const auto height = Half<Float>() * path.startHeight();
        const auto molecules = std::exp(-height / sky::AirDepth::MoleculesHeight) / sky::AirDepth::MoleculesHeight;
        const auto haze = std::exp(-height / sky::AirDepth::HazeHeight) / sky::AirDepth::HazeHeight;
        // (what stands there has the air of the sky behind it above the level, and no edge across it)
        const auto nearness =
            Float8(std::exp(-path.length() / Alike) * min(-y(direction) / BelowTheHorizon, One<Float>()));
        sky::HosekWilkieSky::BandBlocks result;
        for (auto block = Zero<ASizeT>(); block < result.size(); ++block)
        {
            const auto byMolecules = air[block].molecules * Float8(molecules);
            const auto byHaze = air[block].haze * Float8(haze);
            auto ofLights = Zero<Float8>();
            for (const auto& light : outside)
            {
                const auto cosine = dot3(direction, light.direction);
                const auto phaseOfMolecules = static_cast<Float>(3.0 / 16.0) * ReciprocalPi<Float>()
                    * (One<Float>() + cosine * cosine);
                const auto phaseOfHaze = x1(shading::henyeyGreenstein(Float8(cosine), Float8(MeanCosine)));
                ofLights += light.light[block] * exp(-air[block].fromOutside(height, y(light.direction)))
                    * (byMolecules * Float8(phaseOfMolecules) + byHaze * Float8(phaseOfHaze));
            }
            const auto nearby = around[block] + ofLights / (byMolecules + byHaze);
            result[block] = multiplyAdd(nearby - ofHorizon[block], nearness, ofHorizon[block]);
        }
        return result;
    }

    AirVeil SkyShader::passageOf(const sky::AirPath& path, const SpectralContext& context) noexcept
    {
        const auto lengths = sky::AirDepth::lengthsAlong(path, path.length());
        AirVeil veil;
        veil.transmittance = exp(-context.air.through(lengths));
        veil.passed =
            std::exp(-x(context.yellowGreenAir) * lengths.molecules - y(context.yellowGreenAir) * lengths.haze);
        return veil;
    }

    AirVeil SkyShader::veil(const sky::AirPath& path, const SpectralContext& context) const noexcept
    {
        auto result = passageOf(path, context);
        auto share = One<Float8>() - result.transmittance;
        const auto rising = y(path.direction());
        sky::HosekWilkieSky::BandBlocks bands;
        if (rising < Zero<Float>())
        {
            bands = lightOfAir(path, aroundAtNight);
        }
        else
        {
            // (the sky's has the light of all of the air there)
            const auto ofSky = clearSky(path.direction());
            bands = {ofSky[0] + aroundAtNight[0], ofSky[1] + aroundAtNight[1]};
            share = min(
                share / (One<Float8>() - exp(-context.air.fromOutside(Zero<Float>(), rising))), One<Float8>()
            );
        }
        const auto& wavelengths = context.wavelengths;
        auto light = sky::HosekWilkieSky::spectrum(bands, wavelengths) * share;
        if (!context.range.isVisible())
        {
            light *= sky::skyBeyond(wavelengths);
        }
        result.light = spectral::Spectrum{light};
        return result;
    }

    void SkyShader::giveAir(SpectralContext& context) const noexcept
    {
        constexpr auto YellowGreen = static_cast<Float>(555);
        const auto turbidity = getModel().turbidity();
        context.air = sky::AirDepth::of(turbidity, context.wavelengths);
        const auto seen = sky::AirDepth::of(turbidity, Float8(YellowGreen));
        context.yellowGreenAir = Float2(x1(seen.molecules), x1(seen.haze));
    }

    Float SkyShader::clearDistance() const noexcept
    {
        // a half of a step of an image's 256, at the shortest wavelengths that are seen
        constexpr auto Least = static_cast<Float>(0.002);
        const auto violet = sky::AirDepth::of(getModel().turbidity(), Float8(static_cast<Float>(400)));
        return Least / (x1(violet.molecules) / sky::AirDepth::MoleculesHeight
            + x1(violet.haze) / sky::AirDepth::HazeHeight);
    }

    sky::HosekWilkieSky::BandBlocks SkyShader::clearSky(const sky::AirPath& path) const noexcept
    {
        const auto& direction = path.direction();
        const auto meetsGround = path.length() < sky::AirPath::Never;
        const auto ofAir = airLight(path);
        const auto behind = meetsGround ? clearSky(-OneY<Float4>())
                                        : sky::HosekWilkieSky::BandBlocks{Zero<Float8>(), Zero<Float8>()};
        sky::HosekWilkieSky::BandBlocks result;
        for (auto block = Zero<ASizeT>(); block < result.size(); ++block)
        {
            const auto all = air[block].fromOutside(Zero<Float>(), max(y(direction), Zero<Float>()));
            const auto passed = exp(
                meetsGround ? -air[block].along(path, path.length())
                            : -air[block].fromOutside(path.startHeight(), y(direction))
            );
            const auto share = min((One<Float8>() - passed) / (One<Float8>() - exp(-all)), One<Float8>());
            result[block] = multiplyAdd(ofAir[block], share, behind[block] * passed);
        }
        return result;
    }

    Float8 SkyShader::behindTheAir(const BackgroundQuery& query) const noexcept
    {
        // (branches: few skies have stars and moons, and by day nothing glows)
        const auto shown = !heavens.empty() && (starsLight || !query.gathersLight);
        if (!shown && !groundAtNight)
        {
            return Zero<Float8>();
        }
        auto height = y(query.direction);
        const auto& wavelengths = query.spectralContext.wavelengths;
        if (height < Zero<Float>())
        {
            const auto ofGround = groundAtNight ? groundAtNight->at(wavelengths) : Zero<Float8>();
            if (query.gathersLight || !(y(query.from) > Zero<Float>()))
            {
                return ofGround;
            }
            const auto path = sky::AirPath(query.direction, query.from);
            if (path.length() < sky::AirPath::Never)
            {
                return ofGround
                    * exp(-sky::AirDepth::of(getModel().turbidity(), wavelengths).along(path, path.length()));
            }
            // (past the ground: the horizon's)
            height = Zero<Float>();
        }
        auto light = shown ? heavens.radiance(query) : Zero<Float8>();
        if (airglowLayer)
        {
            light += airglowLayer->at(wavelengths) * Float8(sky::airglowLength(height));
        }
        return light * sky::airTransmittance(height, getModel().turbidity(), wavelengths);
    }

    Float SkyShader::nightLuminance(const Float4& direction) const noexcept
    {
        if (!groundAtNight)
        {
            return Zero<Float>();
        }
        const auto height = y(direction);
        if (height < Zero<Float>())
        {
            return sky::luminanceOf(*groundAtNight);
        }
        const auto turbidity = getModel().turbidity();
        const auto ofStars = starsLight
                                 ? heavens.getStars()->glowLuminance(direction)
                * x1(sky::airTransmittance(height, turbidity, Float8(static_cast<Float>(555))))
                                 : Zero<Float>();
        return airglow > Zero<Float>() ? ofStars + airglow * sky::airglowLuminance(height, turbidity) : ofStars;
    }

    std::span<const sky::SkyLight> SkyShader::getLights() const noexcept
    {
        return skyLights;
    }

    const sky::HosekWilkieSky::BandBlocks& SkyShader::skyAtNight() const noexcept
    {
        return aroundAtNight;
    }

    const sky::HosekWilkieSky::BandBlocks& SkyShader::groundBelowNight() const noexcept
    {
        return belowAtNight;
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
            const auto left =
                source.twilight ? source.twilight->ofGround()
                                : sky::HosekWilkieSky::BandBlocks{One<Float8>(), One<Float8>()};
            sum[0] += bands[0] * source.weights[0] * factor * left[0];
            sum[1] += bands[1] * source.weights[1] * factor * left[1];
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
        const auto ofStars = heavens.getStars() ? starIrradiance(normal) : Zero<Float>();
        return airglow > Zero<Float>()
                   ? ofStars
                + airglow * overSky<Float>(
                    [&](const Float4& direction)
                    {
                        return sky::airglowLuminance(y(direction), getModel().turbidity())
                            * max(dot3(direction, normal), Zero<Float>());
                    }
                )
                   : ofStars;
    }

    Float4 SkyShader::meanStarlight() const noexcept
    {
        const auto ofStars = heavens.getStars() ? meanStarRGB() : Zero<Float4>();
        if (!(airglow > Zero<Float>()))
        {
            return ofStars;
        }
        // (half of the directions are the sky's)
        const auto mean = sky::tabulatedLight(
            [&](const Float8& wavelengths)
            {
                return overHeights<Float8>([&](const Float height)
                {
                    return sky::airglow(height, getModel().turbidity(), wavelengths);
                }) * Float8(airglow * ReciprocalPi<Float>() / static_cast<Float>(4));
            }
        );
        return ofStars + sky::displayRGB(mean);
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
