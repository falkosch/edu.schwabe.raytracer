#include "scenemodel/sky_compilation.h"
#include "../stdafx.h"

#include "scenemodel/celestial_places.h"
#include "scenemodel/color_conversion.h"

#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/sky_direction.h>
#include <raytracing/shading/sky/sunlight.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace scenemodel
{
    namespace sky = raytracer::sky;
    using raytracer::spectral::TabulatedSpectrum;

    namespace
    {
        using Light = std::shared_ptr<const TabulatedSpectrum>;

        // The Earth's geometric albedo and radius (km)
        constexpr auto PlanetAlbedo = static_cast<Float>(0.367);
        constexpr auto PlanetRadius = static_cast<Float>(6371);

        [[nodiscard]] Float inRadians(const Float degrees) noexcept
        {
            const auto perDegree = Pi<Float>() / static_cast<Float>(180);
            return degrees * perDegree;
        }

        // A light (null: the Sun's) times a factor
        [[nodiscard]] Light scaled(const Light& light, const Float factor)
        {
            if (factor == One<Float>())
            {
                return light;
            }
            return std::make_shared<const TabulatedSpectrum>(sky::tabulatedLight(
                [&](const Float8& wavelengths)
                {
                    return light ? light->at(wavelengths) * Float8(factor) : Float8(factor);
                }
            ));
        }

        // How large a sun looks from a distance (km), per the Sun from the Earth
        [[nodiscard]] Float sizeFrom(const SunModel& sun, const Float distance) noexcept
        {
            return static_cast<Float>(
                static_cast<double>(sun.radius) / SunModel::SolarRadius * SunModel::AstronomicalUnit
                / static_cast<double>(distance)
            );
        }

        // A sun's light at a distance (km)
        [[nodiscard]] Light sunlightAt(const SunModel& sun, const Float distance)
        {
            return scaled(
                sky::perSunlightOf(sun.temperature, sizeFrom(sun, distance)), max(sun.brightness, Zero<Float>())
            );
        }

        [[nodiscard]] sky::SkyLight lightAt(const BackgroundModel& background, const CelestialPlace& place)
        {
            sky::SkyLight light;
            light.elevation = inRadians(place.elevation);
            light.azimuth = inRadians(background.north + place.azimuth);
            light.angularRadius = inRadians(place.angularRadius);
            return light;
        }

        [[nodiscard]] sky::BodyLook lookOf(const CelestialBodyModel& body)
        {
            const auto reflectanceOf = [](const Color& color)
            {
                return clamp(convert<Float4>(toLinearSRGB(color)), Zero<Float4>(), One<Float4>());
            };
            sky::BodyLook look;
            look.surface = body.surface;
            look.color = zeroW(reflectanceOf(body.color));
            look.seed = static_cast<UInt_32>(body.seed);
            look.plains = body.plains;
            look.craters = body.craters;
            look.bands = body.bands;
            look.turbulence = body.turbulence;
            if (body.rings)
            {
                look.rings = sky::BodyRings{
                    max(body.rings->inner, Zero<Float>()), max(body.rings->outer, Zero<Float>()),
                    zeroW(reflectanceOf(body.rings->color)), body.rings->opacity
                };
            }
            return look;
        }

        // What lights a body: the suns, and the planet it circles, whose disc it sees with the phase that the body
        // itself doesn't have (a Lambertian ball's)
        [[nodiscard]] std::vector<sky::BodyLight>
        lightsOf(const BackgroundModel& background, const CelestialBodyModel& body, const CelestialBodyPlace& place)
        {
            std::vector<sky::BodyLight> lights;
            const auto size = PlanetRadius / place.place.distance;
            for (auto index = Zero<ASizeT>(); index < place.toSuns.size(); ++index)
            {
                const auto& sun = index == Zero<ASizeT>() ? background.sun : background.suns[index - 1];
                if (!(sun.brightness > Zero<Float>()))
                {
                    continue;
                }
                const auto direction = normalize3(zeroW(place.toSuns[index]));
                const auto light = sunlightAt(sun, w(place.toSuns[index]));
                lights.push_back({direction, light});
                if (body.around == OrbitCenter::Planet)
                {
                    const auto cosine =
                        clamp(dot3(direction, place.place.direction), NegativeOne<Float>(), One<Float>());
                    const auto angle = std::acos(cosine);
                    const auto phase = (std::sin(angle) + (Pi<Float>() - angle) * cosine) * ReciprocalPi<Float>();
                    lights.push_back({-place.place.direction, scaled(light, PlanetAlbedo * size * size * phase)});
                }
            }
            return lights;
        }

        // The share of a disc that the bodies leave uncovered
        [[nodiscard]] Float uncoveredShare(const sky::Heavens& heavens, const sky::SkyLight& light)
        {
            const auto center = sky::skyDirection(light.elevation, light.azimuth);
            const auto side = sky::skyDirection(Zero<Float>(), light.azimuth + Half<Float>() * Pi<Float>());
            const auto up = zeroW(cross3(side, center));
            // points evenly spread over it (the golden angle)
            constexpr auto Points = 256;
            constexpr auto GoldenAngle = static_cast<Float>(2.39996323);
            const auto extent = std::tan(light.angularRadius);
            auto sum = Zero<Float>();
            for (auto point = 0; point < Points; ++point)
            {
                const auto radius = extent
                    * vectorization::sqrt((static_cast<Float>(point) + Half<Float>()) / static_cast<Float>(Points));
                const auto turn = GoldenAngle * static_cast<Float>(point);
                const auto direction = normalize3(
                    center + side * Float4(radius * std::cos(turn)) + up * Float4(radius * std::sin(turn))
                );
                sum += heavens.passes(direction, Zero<Float>());
            }
            return sum / static_cast<Float>(Points);
        }
    }

    ASizeT skyLightCount(const BackgroundModel& background) noexcept
    {
        if (background.kind != BackgroundKind::Sky)
        {
            return Zero<ASizeT>();
        }
        const auto shines = [](const auto& light) { return light.brightness > Zero<Float>(); };
        const auto count = (shines(background.sun) ? One<ASizeT>() : Zero<ASizeT>())
            + static_cast<ASizeT>(std::ranges::count_if(background.suns, shines))
            + static_cast<ASizeT>(std::ranges::count_if(background.bodies, shines));
        return background.air ? std::max(count, One<ASizeT>()) : count;
    }

    std::shared_ptr<const TabulatedSpectrum> firstSunlight(const BackgroundModel& background)
    {
        return sunlightAt(background.sun, background.sun.orbit.distance);
    }

    CompiledSky compileSky(const BackgroundModel& background, const SurfaceNoises& noises)
    {
        CompiledSky compiled;
        if (background.kind != BackgroundKind::Sky)
        {
            return compiled;
        }
        const auto places = celestialPlaces(background);

        // the bodies, the nearest first
        std::vector<ASizeT> order(background.bodies.size());
        std::iota(order.begin(), order.end(), Zero<ASizeT>());
        std::ranges::stable_sort(order, {}, [&](const ASizeT index) { return places.bodies[index].place.distance; });
        std::vector<Light> bodyLights(order.size());
        for (const auto index : order)
        {
            const auto& body = background.bodies[index];
            const auto& place = places.bodies[index];
            compiled.bodies.emplace_back(
                lookOf(body), noises(static_cast<UInt_32>(body.seed)), place.place.direction,
                inRadians(place.place.angularRadius), place.axes, lightsOf(background, body, place),
                max(body.brightness, Zero<Float>())
            );
            if (body.brightness > Zero<Float>())
            {
                bodyLights[index] = compiled.bodies.back().perSunlight();
            }
        }

        // the suns, as far as no body hides them
        const sky::Heavens heavens(std::nullopt, compiled.bodies);
        for (auto index = Zero<ASizeT>(); index < places.suns.size(); ++index)
        {
            const auto isFirst = index == Zero<ASizeT>();
            const auto& sun = isFirst ? background.sun : background.suns[index - 1];
            if (!(sun.brightness > Zero<Float>()))
            {
                continue;
            }
            const auto& place = places.suns[index];
            auto light = lightAt(background, place);
            // (the sky's model has a disc of its own size for the Sun: SkyLight's)
            light.angularRadius = min(
                static_cast<Float>(sky::HosekWilkieSky::SolarRadius) * sizeFrom(sun, place.distance),
                static_cast<Float>(1.5)
            );
            light.perSunlight = sunlightAt(sun, place.distance);
            light.uncovered = background.bodies.empty() ? One<Float>() : uncoveredShare(heavens, light);
            light.hasCourse = isFirst;
            compiled.lights.push_back(std::move(light));
        }
        for (auto index = Zero<ASizeT>(); index < places.bodies.size(); ++index)
        {
            if (bodyLights[index])
            {
                auto light = lightAt(background, places.bodies[index].place);
                light.perSunlight = bodyLights[index];
                light.isBody = true;
                compiled.lights.push_back(std::move(light));
            }
        }
        if (compiled.lights.empty() && background.air)
        {
            auto light = lightAt(background, places.suns.front());
            light.uncovered = Zero<Float>();
            compiled.lights.push_back(std::move(light));
        }
        return compiled;
    }
}
