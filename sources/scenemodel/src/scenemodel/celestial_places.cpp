#include "scenemodel/celestial_places.h"
#include "../stdafx.h"

#include "scenemodel/sun_position.h"
#include "scenemodel/true_anomaly.h"

#include <raytracing/shading/sky/uncovered_share.h>

#include <cmath>
#include <numbers>
#include <utility>

namespace scenemodel
{
    namespace
    {
        // The sine and the cosine of an angle in degrees, in all lanes
        [[nodiscard]] std::pair<Float4, Float4> turnOf(const double degrees) noexcept
        {
            const auto radians = degrees * std::numbers::pi / 180.0;
            return {Float4(static_cast<Float>(std::sin(radians))), Float4(static_cast<Float>(std::cos(radians)))};
        }

        [[nodiscard]] Float inDegrees(const Float radians) noexcept
        {
            return radians * static_cast<Float>(180) * ReciprocalPi<Float>();
        }

        // North and east in the scene
        [[nodiscard]] std::pair<Float4, Float4> northAndEast(const BackgroundModel& background) noexcept
        {
            const auto [sine, cosine] = turnOf(static_cast<double>(background.north));
            return {OneX<Float4>() * sine - OneZ<Float4>() * cosine, OneX<Float4>() * cosine + OneZ<Float4>() * sine};
        }

        // The plane that the planet circles its sun in: the vernal equinox, 90 degrees along it, and its pole
        struct Ecliptic
        {
            Float4 equinox;
            Float4 solstice;
            Float4 pole;
        };

        [[nodiscard]] Ecliptic eclipticOf(const BackgroundModel& background) noexcept
        {
            const auto equator = transpose(equatorialFrame(background));
            const auto [sine, cosine] = turnOf(static_cast<double>(background.axialTilt));
            return {
                equator.row0, equator.row1 * cosine + equator.row2 * sine, equator.row2 * cosine - equator.row1 * sine
            };
        }

        // An orbit at a time: where it crosses the ecliptic northwards, its pole, the unit direction from what is
        // circled to what circles it and how far away that is, per the orbit's mean distance; and the direction if it
        // went at an even pace
        struct OrbitPlace
        {
            Float4 node;
            Float4 pole;
            Float4 direction;
            Float distance;
            Float4 evenDirection;
        };

        [[nodiscard]] OrbitPlace
        orbitPlace(const Ecliptic& ecliptic, const OrbitModel& orbit, const double days) noexcept
        {
            const auto [nodeSine, nodeCosine] = turnOf(static_cast<double>(orbit.node));
            const auto [tiltSine, tiltCosine] = turnOf(static_cast<double>(orbit.inclination));
            const auto turns = days / static_cast<double>(orbit.period);
            const auto evenly = static_cast<double>(orbit.start) + 360.0 * (turns - std::floor(turns));
            const auto node = ecliptic.equinox * nodeCosine + ecliptic.solstice * nodeSine;
            const auto levelBeyond = ecliptic.solstice * nodeCosine - ecliptic.equinox * nodeSine;
            const auto beyond = levelBeyond * tiltCosine + ecliptic.pole * tiltSine;
            const auto directionAt = [&](const double degrees)
            {
                const auto [sine, cosine] = turnOf(degrees);
                return node * cosine + beyond * sine;
            };
            OrbitPlace place{
                node, ecliptic.pole * tiltCosine - levelBeyond * tiltSine, directionAt(evenly), One<Float>(), {}
            };
            place.evenDirection = place.direction;
            if (orbit.eccentricity > Zero<Float>())
            {
                constexpr auto PerDegree = std::numbers::pi / 180.0;
                const auto eccentricity = static_cast<double>(orbit.eccentricity);
                const auto nearest = static_cast<double>(orbit.nearest);
                const auto anomaly = trueAnomaly((evenly - nearest) * PerDegree, eccentricity);
                place.direction = directionAt(nearest + anomaly / PerDegree);
                place.distance = static_cast<Float>(
                    (1.0 - eccentricity * eccentricity) / (1.0 + eccentricity * std::cos(anomaly))
                );
            }
            return place;
        }

        // The place of what lies at the vector (km), as large as its radius (km) makes it
        [[nodiscard]] CelestialPlace
        placeAt(const BackgroundModel& background, const Float4& vector, const Float radius) noexcept
        {
            const auto [north, east] = northAndEast(background);
            const auto distance = length3(vector);
            const auto direction = vector / Float4(distance);
            const auto azimuth = inDegrees(std::atan2(dot3(direction, east), dot3(direction, north)));
            return {
                direction, distance, inDegrees(std::asin(clamp(radius / distance, Zero<Float>(), One<Float>()))),
                inDegrees(std::asin(clamp(y(direction), NegativeOne<Float>(), One<Float>()))),
                azimuth < Zero<Float>() ? azimuth + static_cast<Float>(360) : azimuth
            };
        }

        // The body's own axes: its pole tilted from its orbit's about the orbit's crossing, and its turn about it
        [[nodiscard]] MFloat4x4
        axesOf(const CelestialBodyModel& body, const OrbitPlace& orbit, const double days) noexcept
        {
            const auto [tiltSine, tiltCosine] = turnOf(static_cast<double>(body.axialTilt));
            const auto pole = orbit.pole * tiltCosine + zeroW(cross3(orbit.pole, orbit.node)) * tiltSine;
            auto front = orbit.node;
            if (body.rotationPeriod != Zero<Float>())
            {
                const auto turns = days / static_cast<double>(body.rotationPeriod);
                const auto [sine, cosine] = turnOf(360.0 * (turns - std::floor(turns)));
                front = orbit.node * cosine + zeroW(cross3(pole, orbit.node)) * sine;
            }
            else
            {
                // the same side towards what it circles (where its pole doesn't point there); it turns at an even pace,
                // so that on an ellipse it shows a little more of one side and then of the other (libration)
                const auto level = orbit.evenDirection - pole * dot3v(orbit.evenDirection, pole);
                front = length3(level) > static_cast<Float>(1e-3) ? -normalize3(zeroW(level)) : orbit.node;
            }
            return transpose(MFloat4x4(front, pole, zeroW(cross3(front, pole)), OneW<Float4>()));
        }

        // The share of a body's disc in the planet's shadow (CelestialBodyPlace::inShadow): vector, from the planet's
        // middle to it, sun to the first sun (km)
        [[nodiscard]] Float
        shareInShadow(const Float4& vector, const Float radius, const Float4& sun, const Float sunRadius) noexcept
        {
            const auto direction = normalize3(sun);
            const auto behind = -dot3(vector, direction);
            if (!(behind > Zero<Float>()))
            {
                return Zero<Float>();
            }
            // by the middle of the shadow's edge; far away the planet covers a part of the sun alone
            const auto aside = length3(zeroW(vector + direction * Float4(behind)));
            const auto covers = PlanetRadius * length3(sun) / (behind * max(sunRadius, One<Float>()));
            return (One<Float>() - raytracer::sky::uncoveredShare(radius, PlanetRadius, aside))
                * min(covers * covers, One<Float>());
        }
    }

    MFloat4x4 equatorialFrame(const BackgroundModel& background) noexcept
    {
        const auto up = OneY<Float4>();
        const auto [north, east] = northAndEast(background);
        // the hour angles of the right ascensions 0 and 90 degrees are the sidereal time and 90 degrees less
        const auto [latitudeSine, latitudeCosine] = turnOf(static_cast<double>(background.latitude));
        const auto [timeSine, timeCosine] = turnOf(
            static_cast<double>(
                siderealTime(background.day, background.time, background.axialTilt, background.sun.orbit)
            )
        );
        const auto pole = up * latitudeSine + north * latitudeCosine;
        const auto meridian = up * latitudeCosine - north * latitudeSine;
        const auto equinox = meridian * timeCosine - east * timeSine;
        const auto solstice = meridian * timeSine + east * timeCosine;
        return transpose(MFloat4x4(equinox, solstice, pole, OneW<Float4>()));
    }

    CelestialPlaces celestialPlaces(const BackgroundModel& background)
    {
        const auto ecliptic = eclipticOf(background);
        const auto days = static_cast<double>(background.day) - 1.0 + static_cast<double>(background.time) / 24.0;
        CelestialPlaces places;

        // the first sun as the planet's orbit has it
        const auto position = sunPosition(
            background.latitude, background.day, background.time, background.axialTilt, background.sun.orbit
        );
        const auto sunDistance = background.sun.orbit.distance * position.distance;
        const auto [north, east] = northAndEast(background);
        const auto [elevationSine, elevationCosine] = turnOf(static_cast<double>(position.elevation));
        const auto [azimuthSine, azimuthCosine] = turnOf(static_cast<double>(position.azimuth));
        const auto sun = (OneY<Float4>() * elevationSine
                          + (north * azimuthCosine + east * azimuthSine) * elevationCosine)
            * Float4(sunDistance);
        auto& first = places.suns.emplace_back(placeAt(background, sun, background.sun.radius));
        first.elevation = position.elevation;
        first.azimuth = position.azimuth;
        first.distance = sunDistance;
        std::vector<Float4, AlignedAllocator<Float4>> suns{sun};
        for (const auto& further : background.suns)
        {
            const auto orbit = orbitPlace(ecliptic, further.orbit, days);
            suns.push_back(sun + orbit.direction * Float4(further.orbit.distance * orbit.distance));
            places.suns.push_back(placeAt(background, suns.back(), further.radius));
        }

        const auto observer = OneY<Float4>() * Float4(PlanetRadius);
        for (const auto& body : background.bodies)
        {
            const auto orbit = orbitPlace(ecliptic, body.orbit, days);
            const auto middle = body.around == OrbitCenter::Sun ? sun : Zero<Float4>();
            const auto vector = middle + orbit.direction * Float4(body.orbit.distance * orbit.distance);
            auto& place = places.bodies.emplace_back();
            place.fromPlanet = vector;
            place.inShadow = shareInShadow(vector, body.radius, sun, background.sun.radius);
            place.place = placeAt(background, vector - observer, body.radius);
            place.axes = axesOf(body, orbit, days);
            for (const auto& itsSun : suns)
            {
                const auto toSun = zeroW(itsSun - vector);
                place.toSuns.push_back(toSun + OneW<Float4>() * Float4(length3(toSun)));
            }
            const auto cosine = -dot3(normalize3(zeroW(place.toSuns.front())), place.place.direction);
            place.lit = Half<Float>() * (One<Float>() + clamp(cosine, NegativeOne<Float>(), One<Float>()));
        }
        return places;
    }
}
