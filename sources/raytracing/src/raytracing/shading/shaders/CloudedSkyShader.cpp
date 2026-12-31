#include "raytracing/shading/shaders/CloudedSkyShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/sky/air_depth.h"
#include "raytracing/shading/sky/band_wavelengths.h"
#include "raytracing/shading/sky/daylight_beyond.h"
#include "raytracing/shading/sky/sky_direction.h"
#include "raytracing/shading/sky/sunlight.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace raytracer
{
    namespace
    {
        using BandBlocks = sky::HosekWilkieSky::BandBlocks;

        // The size (m) of the shades' texels: a cloud 1500 m away has edges of 14 m in the sun's light
        constexpr auto ShadeTexel = static_cast<Float>(16);

        [[nodiscard]] BandBlocks scaled(const BandBlocks& bands, const Float factor) noexcept
        {
            return {bands[0] * Float8(factor), bands[1] * Float8(factor)};
        }

        [[nodiscard]] BandBlocks sum(const BandBlocks& first, const BandBlocks& second) noexcept
        {
            return {first[0] + second[0], first[1] + second[1]};
        }

        [[nodiscard]] bool same(const BandBlocks& first, const BandBlocks& second) noexcept
        {
            return allTrue(first[0] == second[0]) && allTrue(first[1] == second[1]);
        }

        [[nodiscard]] bool same(const sky::CloudSurroundings& first, const sky::CloudSurroundings& second) noexcept
        {
            const auto sameAir = [](const sky::AirDepth& one, const sky::AirDepth& other)
            {
                return allTrue(one.molecules == other.molecules) && allTrue(one.haze == other.haze);
            };
            return same(first.sky, second.sky) && same(first.ground, second.ground)
                && sameAir(first.air[0], second.air[0]) && sameAir(first.air[1], second.air[1])
                && std::ranges::equal(
                    first.lights, second.lights, [](const sky::CloudLight& one, const sky::CloudLight& other)
                    {
                        return allTrue(one.direction == other.direction) && one.sine == other.sine
                            && same(one.light, other.light);
                    }
                );
        }

        // What the sky's clouds stand in: its suns and moons outside the air, its light on average, its ground
        [[nodiscard]] sky::CloudSurroundings
        surroundingsOf(const SkyShader& shader, const std::vector<std::shared_ptr<const sky::CloudLayer>>& layers)
        {
            sky::CloudSurroundings surroundings;
            surroundings.lights = shader.lightsOutside();
            surroundings.sky = sum(scaled(shader.skyIrradiance(), ReciprocalPi<Float>()), shader.skyAtNight());
            // the ground under the clouds has the light that passes them straight, and about half of the rest
            auto passed = One<Float>();
            for (const auto& layer : layers)
            {
                passed *= layer->meanTransmittance();
            }
            surroundings.ground = scaled(
                sum(shader.clearSky(-OneY<Float4>()), shader.groundBelowNight()), Half<Float>() + Half<Float>() * passed
            );
            surroundings.air = shader.getAir();
            return surroundings;
        }
    }

    // The mean radiance of clouds and the ground below them as seen straight from above
    [[nodiscard]] static BandBlocks brightnessFromAbove(const SkyShader& clearSky, const sky::Clouds& clouds) noexcept
    {
        constexpr auto Places = 64;
        // (over many clouds, spread by the golden ratio)
        constexpr auto Reach = static_cast<Float>(100000);
        constexpr auto StepX = static_cast<Float>(0.7548776662466927);
        constexpr auto StepZ = static_cast<Float>(0.5698402909980532);
        BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
        if (clouds.empty())
        {
            return sum;
        }
        const auto& highest = clouds.getLayers().back()->getParameters();
        const auto& ground = clouds.getSurroundings().ground;
        for (auto place = 0; place < Places; ++place)
        {
            const auto fractionOf = [&](const Float step)
            {
                const auto along = static_cast<Float>(place) * step;
                return (along - std::floor(along)) * Reach;
            };
            const auto from =
                Float4(fractionOf(StepX), highest.height + highest.thickness, fractionOf(StepZ), Zero<Float>());
            const auto path = sky::AirPath(-OneY<Float4>(), from);
            const auto view = clouds.view(path, static_cast<Float>(0.05));
            const auto ofAir = clearSky.airLight(path);
            for (auto block = Zero<ASizeT>(); block < sum.size(); ++block)
            {
                sum[block] += (view.light[block] + ofAir[block] * view.ofSky[block]
                    + ground[block] * Float8(view.transmittance)) * Float8(static_cast<Float>(1.0 / Places));
            }
        }
        return sum;
    }

    CloudedSkyShader::CloudedSkyShader(
        std::unique_ptr<const SkyShader> clearSkyIn, std::vector<std::shared_ptr<const sky::CloudLayer>> layers,
        const Float unitsPerMeter, const CloudedSkyShader* const previous
    )
        : EnvironmentLight(Identity<MFloat4x4>(), One<Float>()), clearSky(std::move(clearSkyIn))
    {
        auto surroundings = surroundingsOf(*clearSky, layers);
        const auto shared = std::make_shared<const sky::Clouds>(std::move(layers), std::move(surroundings));
        const auto& clouds = *shared;
        const auto lights = clearSky->directionalLights();
        const auto isSame = previous && previous->built->unitsPerMeter == unitsPerMeter
            && previous->built->clouds->getLayers() == clouds.getLayers()
            && previous->built->shades.size() == lights.size()
            && same(previous->built->clouds->getSurroundings(), clouds.getSurroundings());
        if (isSame)
        {
            built = previous->built;
        }
        else
        {
            auto map = sky::CloudMap(clouds, [this](const Float4& direction) { return clearSky->clearSky(direction); });
            std::vector<std::shared_ptr<const LightShade>> shades;
            for (const auto& light : lights)
            {
                if (!(light.intensity > Zero<Float>()) || clouds.empty())
                {
                    shades.emplace_back();
                    continue;
                }
                const auto metersPerUnit = Float8(One<Float>() / unitsPerMeter);
                shades.push_back(std::make_shared<const LightShade>(
                    light.direction, ShadeTexel * unitsPerMeter,
                    [shared, metersPerUnit, direction = light.direction](const Float3x8& points)
                    {
                        return shared->passes(
                            Float3x8(
                                points.soaX * metersPerUnit, points.soaY * metersPerUnit, points.soaZ * metersPerUnit
                            ),
                            direction
                        );
                    },
                    clouds.lowestBase() * unitsPerMeter
                ));
            }
            built = std::make_shared<const Built>(
                shared, std::move(map), brightnessFromAbove(*clearSky, clouds), std::move(shades), unitsPerMeter
            );
        }

        // the ground: what the sky, its clouds and the suns light of it, per what they do without clouds
        const auto& skyOnGround = clearSky->skyIrradiance();
        auto before = skyOnGround;
        auto now = built->map.irradiance();
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto facing = clearSky->sunlightFacing(index);
            const auto sine = max(y(lights[index].direction), Zero<Float>());
            for (auto block = Zero<ASizeT>(); block < now.size(); ++block)
            {
                before[block] += facing[block] * Float8(sine);
                now[block] += facing[block] * Float8(sine * passedOf(index));
            }
        }
        ground = clearSky->clearSky(-OneY<Float4>());
        for (auto block = Zero<ASizeT>(); block < ground.size(); ++block)
        {
            ground[block] *= select(before[block] > Zero<Float8>(), now[block] / before[block], One<Float8>());
        }

        const auto sampler = isSame ? previous->getDirections() : nullptr;
        setDirections(
            sampler && same(previous->ground, ground)
                    && std::ranges::all_of(
                        std::array{OneY<Float4>(), -OneY<Float4>()}, [&](const Float4& direction)
                        {
                            return previous->clearSky->nightLuminance(direction)
                                == clearSky->nightLuminance(direction);
                        }
                    )
                ? sampler
                : std::make_shared<const EnvironmentSampler>(
                    [this](const Float4& direction)
                    {
                        const auto below = y(direction) < Zero<Float>();
                        const auto night = clearSky->nightLuminance(direction);
                        const auto passed = !(night > Zero<Float>()) ? Zero<Float>()
                            : below ? built->clouds->meanTransmittance()
                                    : built->map.at(direction).transmittance;
                        return max(
                            sky::HosekWilkieSky::luminanceOf(below ? ground : built->map.at(direction).bands)
                                + night * passed, Zero<Float>()
                        );
                    }
                )
        );
    }

    CloudedSkyShader::~CloudedSkyShader() = default;

    Float CloudedSkyShader::passedOf(const ASizeT light) const noexcept
    {
        return built->shades[light] ? built->shades[light]->mean() : One<Float>();
    }

    spectral::Spectrum CloudedSkyShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        const auto& context = query.spectralContext;
        const auto& clouds = *built->clouds;
        const auto below = y(query.direction) < Zero<Float>();
        // the light of the ground (or of the clouds from above), of the sky and its clouds, the clouds' share of that,
        // and how much of what stands behind the air passes
        BandBlocks bands{Zero<Float8>(), Zero<Float8>()};
        BandBlocks ofGround{Zero<Float8>(), Zero<Float8>()};
        auto ofClouds = Zero<Float>();
        auto transmittance = Zero<Float>();
        if (query.gathersLight || (below && !(y(query.from) > Zero<Float>())))
        {
            // (a branch: few points lie as high as clouds)
            const auto above = y(query.from) > clouds.lowest() ? clouds.shareAbove(y(query.from)) : One<Float>();
            const auto mixed = [above](const BandBlocks& under, const BandBlocks& over)
            {
                return BandBlocks{
                    over[0] + (under[0] - over[0]) * Float8(above), over[1] + (under[1] - over[1]) * Float8(above)
                };
            };
            if (below)
            {
                ofGround = above < One<Float>() ? mixed(ground, built->fromAbove) : ground;
                transmittance = clouds.meanTransmittance();
            }
            else
            {
                const auto radiance = built->map.at(query.direction);
                bands = above < One<Float>() ? mixed(radiance.bands, clearSky->clearSky(query.direction))
                                             : radiance.bands;
                ofClouds = radiance.ofClouds * above;
                transmittance = One<Float>() + (radiance.transmittance - One<Float>()) * above;
            }
        }
        else
        {
            const auto path = sky::AirPath(query.direction, query.from);
            const auto meetsGround = path.length() < sky::AirPath::Never;
            const auto view = clouds.view(path, query.spread);
            const auto clear = clearSky->airLight(path);
            const auto& air = clearSky->getAir();
            for (auto block = Zero<ASizeT>(); block < bands.size(); ++block)
            {
                bands[block] = multiplyAdd(clear[block], view.ofSky[block], view.light[block]);
                if (meetsGround)
                {
                    ofGround[block] = ground[block] * exp(-air[block].along(path, path.length()))
                        * Float8(view.transmittance);
                }
            }
            transmittance = view.transmittance * (meetsGround ? clouds.meanTransmittance() : One<Float>());
            const auto luminance = sky::HosekWilkieSky::luminanceOf(bands);
            ofClouds = luminance > Zero<Float>() ? sky::HosekWilkieSky::luminanceOf(view.light) / luminance
                                                 : Zero<Float>();
        }
        auto radiance = spectrumOf(bands, ofClouds, context);
        if (below)
        {
            // most of the ground's light is the sun's
            radiance += spectrumOf(ofGround, clearSky->isSunlit() ? One<Float>() : Zero<Float>(), context);
        }
        if (transmittance > Zero<Float>())
        {
            radiance += clearSky->behindTheAir(query) * Float8(transmittance);
        }
        return spectral::Spectrum{radiance};
    }

    Float8 CloudedSkyShader::spectrumOf(
        const BandBlocks& bands, const Float ofClouds, const SpectralContext& context
    ) noexcept
    {
        const auto& wavelengths = context.wavelengths;
        const auto radiance = sky::HosekWilkieSky::spectrum(bands, wavelengths);
        if (context.range.isVisible())
        {
            return radiance;
        }
        // to a sensor the light beyond the model's bands: the clouds' is the suns' most of all
        return radiance * (sky::skyBeyond(wavelengths)
            + (sky::sunBeyond(wavelengths) - sky::skyBeyond(wavelengths)) * Float8(ofClouds));
    }

    AirVeil CloudedSkyShader::veil(
        const sky::AirPath& path, const SpectralContext& context, const Float spread
    ) const noexcept
    {
        const auto view = built->clouds->view(path, spread);
        // (a branch: most ways between high places meet none)
        if (!(view.transmittance < One<Float>()))
        {
            return clearSky->veil(path, context);
        }
        const auto clear = clearSky->airLight(path);
        const auto bands = BandBlocks{
            multiplyAdd(clear[0], view.ofSky[0], view.light[0]), multiplyAdd(clear[1], view.ofSky[1], view.light[1])
        };
        const auto luminance = sky::HosekWilkieSky::luminanceOf(bands);
        const auto ofClouds = luminance > Zero<Float>()
                                  ? sky::HosekWilkieSky::luminanceOf(view.light) / luminance
                                  : Zero<Float>();
        auto veil = clearSky->passageOf(path, context);
        veil.light = spectral::Spectrum{spectrumOf(bands, ofClouds, context)};
        veil.transmittance *= spectral::SpectralVector(view.transmittance);
        veil.passed *= view.transmittance;
        return veil;
    }

    bool CloudedSkyShader::samplesImage() const noexcept
    {
        return true;
    }

    bool CloudedSkyShader::showsPoints() const noexcept
    {
        return true;
    }

    Float CloudedSkyShader::passesDiscs(const BackgroundQuery& query, const Float distance) const noexcept
    {
        const auto passed = clearSky->passesDiscs(query, distance);
        // (a branch: the march is dear)
        if (!(passed > Zero<Float>()))
        {
            return passed;
        }
        return passed
            * built->clouds->view(sky::AirPath(query.direction, query.from), query.spread).transmittance;
    }

    Float4 CloudedSkyShader::meanRGB() const noexcept
    {
        // the sky's upper half, the ground's lower one and the suns' light, spread over all directions
        auto bands = built->map.sum();
        for (auto block = Zero<ASizeT>(); block < bands.size(); ++block)
        {
            bands[block] += ground[block] * Float8(Two<Float>() * Pi<Float>());
            for (auto index = Zero<ASizeT>(); index < built->shades.size(); ++index)
            {
                bands[block] += clearSky->sunlightFacing(index)[block] * Float8(passedOf(index));
            }
        }
        return SkyShader::displayRGB(scaled(bands, One<Float>() / (static_cast<Float>(4) * Pi<Float>())))
            + clearSky->meanStarlight() * Float4(built->clouds->meanTransmittance());
    }

    const SkyShader& CloudedSkyShader::getClearSky() const noexcept
    {
        return *clearSky;
    }

    const sky::Clouds& CloudedSkyShader::getClouds() const noexcept
    {
        return *built->clouds;
    }

    std::shared_ptr<const sky::Clouds> CloudedSkyShader::shareClouds() const noexcept
    {
        return built->clouds;
    }

    const std::vector<std::shared_ptr<const LightShade>>& CloudedSkyShader::getShades() const noexcept
    {
        return built->shades;
    }

    std::vector<LightInfo> CloudedSkyShader::directionalLights() const
    {
        auto lights = clearSky->directionalLights();
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            lights[index].shade = built->shades[index];
        }
        return lights;
    }

    Float CloudedSkyShader::daylight(const Float4& normal) const noexcept
    {
        // (at night the sampler, whose irradiance it is, has the stars and the airglow)
        auto sum = irradiance(normal)
            + (clearSky->nightLuminance(OneY<Float4>()) > Zero<Float>()
                   ? Zero<Float>()
                   : clearSky->starlight(normal) * built->clouds->meanTransmittance());
        const auto lights = clearSky->getLights();
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto cosine = dot3(normal, sky::skyDirection(lights[index].elevation, lights[index].azimuth));
            sum += sky::HosekWilkieSky::luminanceOf(clearSky->sunlightFacing(index))
                * max(cosine, Zero<Float>()) * passedOf(index);
        }
        return sum;
    }
}
