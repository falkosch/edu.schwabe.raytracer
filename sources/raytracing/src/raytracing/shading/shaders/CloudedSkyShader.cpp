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
#include <functional>
#include <utility>

namespace raytracer
{
    namespace
    {
        using BandBlocks = sky::HosekWilkieSky::BandBlocks;

        // The size (m) of the shades' texels: a cloud 1500 m away has edges of 14 m in the sun's light
        constexpr auto ShadeTexel = static_cast<Float>(16);

        // The bands' wavelengths, the lanes beyond the last band as it
        [[nodiscard]] Float8 heldWavelengths(const ASizeT block) noexcept
        {
            return min(sky::bandWavelengths(block), Float8(static_cast<Float>(720)));
        }

        [[nodiscard]] BandBlocks scaled(const BandBlocks& bands, const Float factor) noexcept
        {
            return {bands[0] * Float8(factor), bands[1] * Float8(factor)};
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
            for (const auto& light : shader.getLights())
            {
                // (sunlight has a sky's scale: what is left is how bright the sky is set)
                const auto brightness = shader.getExposure() / sky::skyExposure() * light.uncovered;
                const auto bandsOf = [&](const ASizeT block)
                {
                    const auto wavelengths = heldWavelengths(block);
                    const auto bands = sky::sunlight(wavelengths) * Float8(brightness);
                    return light.perSunlight ? bands * light.perSunlight->at(wavelengths) : bands;
                };
                const auto bands = BandBlocks{bandsOf(0), bandsOf(1)};
                if (sky::HosekWilkieSky::luminanceOf(bands) > Zero<Float>())
                {
                    surroundings.lights.push_back(sky::CloudLight{
                        sky::skyDirection(light.elevation, light.azimuth), std::sin(light.angularRadius), bands
                    });
                }
            }
            std::ranges::stable_sort(
                surroundings.lights, std::ranges::greater{},
                [](const sky::CloudLight& light) { return sky::HosekWilkieSky::luminanceOf(light.light); }
            );
            surroundings.sky = scaled(shader.skyIrradiance(), ReciprocalPi<Float>());
            // the ground under the clouds has the light that passes them straight, and about half of the rest
            auto passed = One<Float>();
            for (const auto& layer : layers)
            {
                passed *= layer->meanTransmittance();
            }
            surroundings.ground =
                scaled(shader.clearSky(-OneY<Float4>()), Half<Float>() + Half<Float>() * passed);
            const auto turbidity = shader.getModel().turbidity();
            surroundings.air = {
                sky::AirDepth::of(turbidity, heldWavelengths(0)), sky::AirDepth::of(turbidity, heldWavelengths(1))
            };
            return surroundings;
        }
    }

    CloudedSkyShader::CloudedSkyShader(
        std::unique_ptr<const SkyShader> clearSkyIn, std::vector<std::shared_ptr<const sky::CloudLayer>> layers,
        const Float unitsPerMeter, const CloudedSkyShader* const previous
    )
        : EnvironmentLight(Identity<MFloat4x4>(), One<Float>()), clearSky(std::move(clearSkyIn))
    {
        auto surroundings = surroundingsOf(*clearSky, layers);
        auto clouds = sky::Clouds(std::move(layers), std::move(surroundings));
        const auto lights = clearSky->directionalLights();
        const auto isSame = previous && previous->built->unitsPerMeter == unitsPerMeter
            && previous->built->clouds.getLayers() == clouds.getLayers()
            && previous->built->shades.size() == lights.size()
            && same(previous->built->clouds.getSurroundings(), clouds.getSurroundings());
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
                    [&](const Float3x8& points)
                    {
                        return clouds.passes(
                            Float3x8(
                                points.soaX * metersPerUnit, points.soaY * metersPerUnit, points.soaZ * metersPerUnit
                            ),
                            light.direction
                        );
                    }
                ));
            }
            built = std::make_shared<const Built>(std::move(clouds), std::move(map), std::move(shades), unitsPerMeter);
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
                ? sampler
                : std::make_shared<const EnvironmentSampler>(
                    [this](const Float4& direction)
                    {
                        return max(
                            sky::HosekWilkieSky::luminanceOf(
                                y(direction) < Zero<Float>() ? ground : built->map.at(direction).bands
                            ), Zero<Float>()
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
        const auto& wavelengths = context.wavelengths;
        const auto visible = context.range.isVisible();
        if (y(query.direction) < Zero<Float>())
        {
            const auto radiance = sky::HosekWilkieSky::spectrum(ground, wavelengths);
            return spectral::Spectrum{
                visible ? radiance
                        : radiance * (clearSky->isSunlit() ? sky::sunBeyond(wavelengths) : sky::skyBeyond(wavelengths))
            };
        }
        // to a sensor the light beyond the model's bands: the clouds' is the suns' most of all
        const auto beyond = [&](const Float ofClouds)
        {
            return sky::skyBeyond(wavelengths)
                + (sky::sunBeyond(wavelengths) - sky::skyBeyond(wavelengths)) * Float8(ofClouds);
        };
        BandBlocks bands;
        auto ofClouds = Zero<Float>();
        auto transmittance = One<Float>();
        if (query.gathersLight)
        {
            const auto radiance = built->map.at(query.direction);
            bands = radiance.bands;
            ofClouds = radiance.ofClouds;
            transmittance = radiance.transmittance;
        }
        else
        {
            const auto view = built->clouds.view(query.direction, query.spread);
            const auto clear = clearSky->clearSky(query.direction);
            bands = {
                multiplyAdd(clear[0], view.ofSky[0], view.light[0]), multiplyAdd(clear[1], view.ofSky[1], view.light[1])
            };
            transmittance = view.transmittance;
            if (!visible)
            {
                const auto luminance = sky::HosekWilkieSky::luminanceOf(bands);
                ofClouds = luminance > Zero<Float>() ? sky::HosekWilkieSky::luminanceOf(view.light) / luminance
                                                     : Zero<Float>();
            }
        }
        auto radiance = sky::HosekWilkieSky::spectrum(bands, wavelengths);
        if (!visible)
        {
            radiance *= beyond(ofClouds);
        }
        if (transmittance > Zero<Float>())
        {
            radiance += clearSky->behindTheAir(query) * Float8(transmittance);
        }
        return spectral::Spectrum{radiance};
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
        return passed > Zero<Float>() ? passed * built->clouds.view(query.direction, query.spread).transmittance
                                      : passed;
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
            + clearSky->meanStarlight() * Float4(built->clouds.meanTransmittance());
    }

    const SkyShader& CloudedSkyShader::getClearSky() const noexcept
    {
        return *clearSky;
    }

    const sky::Clouds& CloudedSkyShader::getClouds() const noexcept
    {
        return built->clouds;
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
        auto sum = irradiance(normal) + clearSky->starlight(normal) * built->clouds.meanTransmittance();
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
