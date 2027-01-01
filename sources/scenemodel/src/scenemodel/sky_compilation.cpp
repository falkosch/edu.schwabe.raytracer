#include "scenemodel/sky_compilation.h"
#include "../stdafx.h"

#include "scenemodel/celestial_places.h"
#include "scenemodel/color_conversion.h"

#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/HosekWilkieSky.h>
#include <raytracing/shading/sky/sky_direction.h>
#include <raytracing/shading/sky/sunlight.h>
#include <raytracing/shading/sky/uncovered_share.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <numeric>
#include <span>
#include <limits>
#include <utility>

namespace scenemodel
{
    namespace sky = raytracer::sky;
    using raytracer::spectral::TabulatedSpectrum;

    namespace
    {
        using Light = std::shared_ptr<const TabulatedSpectrum>;

        // The Earth's geometric albedo, and the height over which its air thins to 1/e per its radius
        constexpr auto PlanetAlbedo = static_cast<Float>(0.367);
        constexpr auto PlanetAirHeight = static_cast<Float>(8.0 / 6371.0);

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

        // Its power on a surface facing it from there at all wavelengths, as a black body (W / m^2)
        [[nodiscard]] Float sunsPowerAt(const SunModel& sun, const Float distance) noexcept
        {
            constexpr auto StefanBoltzmann = 5.670374e-8;
            const auto size = static_cast<double>(sun.radius) / static_cast<double>(distance);
            const auto square = static_cast<double>(sun.temperature) * static_cast<double>(sun.temperature);
            return static_cast<Float>(StefanBoltzmann * square * square * size * size)
                * max(sun.brightness, Zero<Float>());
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

        [[nodiscard]] const SunModel& sunOf(const BackgroundModel& background, const ASizeT index) noexcept
        {
            return index == Zero<ASizeT>() ? background.sun : background.suns[index - One<ASizeT>()];
        }

        // What may stand between a body and the suns: the planet and the other bodies
        [[nodiscard]] std::vector<sky::BodyShadow>
        shadowsOn(const BackgroundModel& background, const CelestialPlaces& places, const ASizeT index)
        {
            const auto perRadius = One<Float>() / background.bodies[index].radius;
            const auto& place = places.bodies[index].fromPlanet;
            std::vector shadows{sky::BodyShadow{
                zeroW(place) * Float4(-perRadius), PlanetRadius * perRadius,
                background.air ? PlanetAirHeight : Zero<Float>()
            }};
            for (auto other = Zero<ASizeT>(); other < background.bodies.size(); ++other)
            {
                if (other != index)
                {
                    shadows.push_back({
                        zeroW(places.bodies[other].fromPlanet - place) * Float4(perRadius),
                        background.bodies[other].radius * perRadius
                    });
                }
            }
            return shadows;
        }

        // The share of a sun's disc that nearer suns leave a body: toSuns, the vectors from there (their lengths in w)
        [[nodiscard]] Float shareForBody(
            const BackgroundModel& background, const std::span<const Float4> toSuns, const ASizeT index
        ) noexcept
        {
            const auto radiusOf = [&](const ASizeT sun) { return sunOf(background, sun).radius / w(toSuns[sun]); };
            auto share = One<Float>();
            for (auto other = Zero<ASizeT>(); other < toSuns.size(); ++other)
            {
                if (sunOf(background, other).brightness > Zero<Float>() && w(toSuns[other]) < w(toSuns[index]))
                {
                    const auto apart = length3(normalize3(zeroW(toSuns[other])) - normalize3(zeroW(toSuns[index])));
                    share *= sky::uncoveredShare(radiusOf(index), radiusOf(other), apart);
                }
            }
            return share;
        }

        // What lights a body: the suns, and the planet it circles, whose disc it sees with the phase that the body
        // itself doesn't have (a Lambertian ball's)
        [[nodiscard]] std::vector<sky::BodyLight>
        lightsOf(const BackgroundModel& background, const CelestialPlaces& places, const ASizeT index)
        {
            const auto& body = background.bodies[index];
            const auto& place = places.bodies[index];
            const auto shadows = shadowsOn(background, places, index);
            std::vector<sky::BodyLight> lights;
            const auto size = PlanetRadius / place.place.distance;
            for (auto sunIndex = Zero<ASizeT>(); sunIndex < place.toSuns.size(); ++sunIndex)
            {
                const auto& sun = sunOf(background, sunIndex);
                const auto share = shareForBody(background, place.toSuns, sunIndex);
                if (!(sun.brightness * share > Zero<Float>()))
                {
                    continue;
                }
                const auto direction = normalize3(zeroW(place.toSuns[sunIndex]));
                const auto distance = w(place.toSuns[sunIndex]);
                const auto light = scaled(sunlightAt(sun, distance), share);
                const auto watts = share * sunsPowerAt(sun, distance);
                lights.push_back({direction, light, std::atan(sun.radius / distance), shadows, watts});
                if (body.around == OrbitCenter::Planet)
                {
                    const auto cosine =
                        clamp(dot3(direction, place.place.direction), NegativeOne<Float>(), One<Float>());
                    const auto angle = std::acos(cosine);
                    const auto phase = (std::sin(angle) + (Pi<Float>() - angle) * cosine) * ReciprocalPi<Float>();
                    const auto reflected = PlanetAlbedo * size * size * phase;
                    lights.push_back(
                        {-place.place.direction, scaled(light, reflected), Zero<Float>(), {}, reflected * watts}
                    );
                }
            }
            return lights;
        }

        // The bodies by their distance, the nearest first
        [[nodiscard]] std::vector<ASizeT> byDistance(const CelestialPlaces& places)
        {
            std::vector<ASizeT> order(places.bodies.size());
            std::iota(order.begin(), order.end(), Zero<ASizeT>());
            std::ranges::stable_sort(order, {}, [&](const ASizeT index)
            {
                return places.bodies[index].place.distance;
            });
            return order;
        }

        // How long it takes to turn once (days): one that shows what it circles the same side has its sun rise and set
        // by its orbit, or never where that is the sun
        [[nodiscard]] Float turnOf(const CelestialBodyModel& body) noexcept
        {
            if (body.rotationPeriod != Zero<Float>())
            {
                return vectorization::abs(body.rotationPeriod);
            }
            return body.around == OrbitCenter::Planet ? body.orbit.period : std::numeric_limits<Float>::infinity();
        }

        [[nodiscard]] sky::CelestialBody bodyOf(
            const BackgroundModel& background, const CelestialPlaces& places, const ASizeT index,
            const SurfaceNoises& noises, std::vector<sky::BodyLight> lights
        )
        {
            const auto& body = background.bodies[index];
            const auto& place = places.bodies[index];
            return {
                lookOf(body), noises(static_cast<UInt_32>(body.seed)), place.place.direction,
                inRadians(place.place.angularRadius), place.axes, std::move(lights),
                max(body.brightness, Zero<Float>()), place.place.distance, turnOf(body)
            };
        }

        // The direction to a light, and the chord between unit directions that its disc reaches from there
        [[nodiscard]] Float4 middleOf(const sky::SkyLight& light) noexcept
        {
            return sky::skyDirection(light.elevation, light.azimuth);
        }

        [[nodiscard]] Float chordOf(const Float angle) noexcept
        {
            return Two<Float>() * std::sin(Half<Float>() * angle);
        }

        // The share of a sun's light that shows: before its disc stand bodies (what passes them) and nearer suns. Of its
        // light, not of its area: the disc is darker towards its rim (LightInfo::limbDarkened), so a thin crescent
        // has less than its area tells (6 % of the area: two thirds of that). By the darkening at 560 nm, where the
        // eye sees best: the crescent's blue is up to a fifth less than that and its red a tenth more, which the
        // light doesn't show (one share for all wavelengths)
        [[nodiscard]] Float shownShare(
            const sky::SkyLight& light, const sky::Heavens& bodies, const std::span<const sky::SkyLight> nearer
        )
        {
            const auto center = middleOf(light);
            const auto side = sky::skyDirection(Zero<Float>(), light.azimuth + Half<Float>() * Pi<Float>());
            const auto up = zeroW(cross3(side, center));
            // points evenly spread over it (the golden angle)
            constexpr auto Points = 256;
            constexpr auto GoldenAngle = static_cast<Float>(2.39996323);
            constexpr ASizeT YellowGreenBand = 6;
            const auto extent = std::tan(light.angularRadius);
            auto sum = Zero<Float>();
            auto whole = Zero<Float>();
            for (auto point = 0; point < Points; ++point)
            {
                // (the squared share of the radius)
                const auto share = (static_cast<Float>(point) + Half<Float>()) / static_cast<Float>(Points);
                const auto weight = static_cast<Float>(sky::HosekWilkieSky::limbDarkeningAt(
                    YellowGreenBand, std::sqrt(1.0 - static_cast<double>(share))
                ));
                whole += weight;
                const auto radius = extent * vectorization::sqrt(share);
                const auto turn = GoldenAngle * static_cast<Float>(point);
                const auto direction = normalize3(
                    center + side * Float4(radius * std::cos(turn)) + up * Float4(radius * std::sin(turn))
                );
                const auto hidden = std::ranges::any_of(nearer, [&](const sky::SkyLight& sun)
                {
                    return length3(direction - middleOf(sun)) <= chordOf(sun.angularRadius);
                });
                sum += hidden ? Zero<Float>() : weight * bodies.passes(direction, Zero<Float>(), light.distance);
            }
            return sum / whole;
        }

        // The suns that shine, as far as nothing hides them; bodies: gives the sky's, asked for where one of them may
        // stand before a sun
        [[nodiscard]] std::vector<sky::SkyLight> sunsOf(
            const BackgroundModel& background, const CelestialPlaces& places,
            const std::function<sky::Heavens()>& bodies
        )
        {
            std::vector<sky::SkyLight> suns;
            for (auto index = Zero<ASizeT>(); index < places.suns.size(); ++index)
            {
                const auto& sun = sunOf(background, index);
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
                light.distance = place.distance;
                light.hasCourse = true;
                suns.push_back(std::move(light));
            }
            for (auto& light : suns)
            {
                const auto center = middleOf(light);
                std::vector<sky::SkyLight> nearer;
                std::ranges::copy_if(suns, std::back_inserter(nearer), [&](const sky::SkyLight& other)
                {
                    return other.distance < light.distance
                        && length3(middleOf(other) - center)
                        < chordOf(other.angularRadius) + chordOf(light.angularRadius);
                });
                auto met = false;
                for (auto index = Zero<ASizeT>(); index < places.bodies.size() && !met; ++index)
                {
                    const auto& place = places.bodies[index].place;
                    const auto& rings = background.bodies[index].rings;
                    const auto reach = rings ? max(rings->outer, One<Float>()) : One<Float>();
                    met = place.distance < light.distance
                        && length3(place.direction - center)
                        < chordOf(light.angularRadius) + Two<Float>() * reach * inRadians(place.angularRadius);
                }
                if (met || !nearer.empty())
                {
                    light.uncovered = shownShare(light, met ? bodies() : sky::Heavens(), nearer);
                }
            }
            return suns;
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

    std::vector<sky::SkyLight> compileSuns(const BackgroundModel& background, const SurfaceNoises& noises)
    {
        if (background.kind != BackgroundKind::Sky)
        {
            return {};
        }
        const auto places = celestialPlaces(background);
        return sunsOf(background, places, [&]
        {
            std::vector<sky::CelestialBody> bodies;
            for (const auto index : byDistance(places))
            {
                bodies.push_back(bodyOf(background, places, index, noises, {}));
            }
            return sky::Heavens(std::nullopt, std::move(bodies));
        });
    }

    CompiledSky compileSky(const BackgroundModel& background, const SurfaceNoises& noises)
    {
        CompiledSky compiled;
        if (background.kind != BackgroundKind::Sky)
        {
            return compiled;
        }
        const auto places = celestialPlaces(background);
        std::vector<Light> bodyLights(places.bodies.size());
        for (const auto index : byDistance(places))
        {
            compiled.bodies.push_back(
                bodyOf(background, places, index, noises, lightsOf(background, places, index))
            );
            if (background.bodies[index].brightness > Zero<Float>())
            {
                bodyLights[index] = compiled.bodies.back().perSunlight();
            }
        }
        compiled.lights = sunsOf(background, places, [&] { return sky::Heavens(std::nullopt, compiled.bodies); });
        for (auto index = Zero<ASizeT>(); index < places.bodies.size(); ++index)
        {
            if (bodyLights[index])
            {
                auto light = lightAt(background, places.bodies[index].place);
                light.perSunlight = bodyLights[index];
                light.distance = places.bodies[index].place.distance;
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
