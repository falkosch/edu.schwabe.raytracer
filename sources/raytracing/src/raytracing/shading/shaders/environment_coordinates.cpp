#include "raytracing/shading/shaders/environment_coordinates.h"
#include "../../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <limits>

namespace raytracer
{
    namespace
    {
        Float4 fisheyeDomeCoordinates(const Float4& direction) noexcept
        {
            const auto uv = multiplyAdd(Half<Float4>(), xz_xz(direction, direction), Half<Float4>());
            return blend<false, false, true, true>(uv, Zero<Float4>());
        }

        // The ball as photographed along -z, whose center shows +z, rotated by 180 degrees around y so that its center
        // shows -z: u = 0.5 - x / m, v = 0.5 + y / m with m = 2 * sqrt(x^2 + y^2 + (1 - z)^2)
        Float4 mirrorBallCoordinates(const Float4& direction) noexcept
        {
            const auto towardsBack = direction - OneZ<Float4>();
            const auto m = max(Two<Float4>() * length3v(towardsBack), Float4(std::numeric_limits<Float>::min()));
            const auto signs = Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            return multiplyAdd(direction / m, signs, blend<false, false, true, true>(Half<Float4>(), Zero<Float4>()));
        }

        // The same orientation as the mirror ball, with a radius of angle / (2 pi) for the angle to -z. One angle per
        // direction, by the scalar acos: the vector atan2 of its cosine and sine, with the rest in lanes, took 8.7 to
        // 9.7 ns against 7.8 to 8.2 ns (the all-sky fisheye's angle is the same case).
        Float4 angularMapCoordinates(const Float4& direction) noexcept
        {
            const auto angle = vectorization::acos(clamp(-z(direction), NegativeOne<Float>(), One<Float>()));
            const auto sine =
                max(vectorization::sqrt(sqr(x(direction)) + sqr(y(direction))), std::numeric_limits<Float>::min());
            const auto scale = Half<Float>() * ReciprocalPi<Float>() * angle / sine;
            return Float4(
                Half<Float>() - x(direction) * scale, Half<Float>() + y(direction) * scale, Zero<Float>(), Zero<Float>()
            );
        }

        // The radius horizonRadius * angle / (pi / 2) for the angle to the zenith, towards (x, z) as with the dome. The
        // nadir has no such direction: it takes -z's.
        Float4 allSkyFisheyeCoordinates(const Float4& direction, const Float horizonRadius) noexcept
        {
            const auto angle = vectorization::acos(clamp(y(direction), NegativeOne<Float>(), One<Float>()));
            const auto sine = vectorization::sqrt(sqr(x(direction)) + sqr(z(direction)));
            const auto onAxis = !(sine > std::numeric_limits<Float>::min());
            const auto towardsX = onAxis ? Zero<Float>() : x(direction) / sine;
            const auto towardsZ = onAxis ? NegativeOne<Float>() : z(direction) / sine;
            const auto radius = horizonRadius * Two<Float>() * ReciprocalPi<Float>() * angle;
            return Float4(
                multiplyAdd(radius, towardsX, Half<Float>()), multiplyAdd(radius, towardsZ, Half<Float>()),
                Zero<Float>(), Zero<Float>()
            );
        }

        Float4 latitudeLongitudeCoordinates(const Float4& direction) noexcept
        {
            // The azimuth from -z towards +x (vectorization's atan2 takes x first: std::atan2(x, -z)) and the polar
            // angle in two lanes of one atan2: acos(y) is the angle of the point (y, sqrt(1 - y^2)); the other lanes
            // take the angle of (1, 0), which is 0. (std's acos and atan2 one after the other: 31 ns against 14 ns,
            // measured for the sphere lights' irradiance.)
            const auto one = One<Float4>();
            const auto sines = sqrt(max(one - direction * direction, Zero<Float4>()));
            const auto firsts = blend<false, false, true, true>(
                swizzle<2, 1, 2, 3>(direction) * Float4(NegativeOne<Float>(), One<Float>(), One<Float>(), One<Float>()),
                one
            );
            const auto seconds = blend<false, false, true, true>(
                blend<false, true, false, false>(xxxx(direction), sines), Zero<Float4>()
            );
            const auto angles = atan2(firsts, seconds);
            return multiplyAdd(
                angles, Float4(RadianToUniform<Float>(), -ReciprocalPi<Float>(), Zero<Float>(), Zero<Float>()),
                Float4(Half<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())
            );
        }

        // The footprint on a disc projection, whose radius (r at the direction) grows by radial per radian away from
        // its center and which shows a radian across that by tangential
        Float4 discFootprint(
            const Float4& coordinates, const Float radial, const Float tangential, const Float spread
        ) noexcept
        {
            const auto fromCenter = blend<false, false, true, true>(coordinates - Half<Float4>(), Zero<Float4>());
            const auto radius = length3(fromCenter);
            const auto outwards =
                radius > Epsilon<Float>() ? fromCenter / Float4(radius) : OneX<Float4>();
            // The circle around the center bends away from the straight footprint by l^2 / (8 r): by no more than half
            // of how thick the footprint is, or a sixteenth of the spread where the disc's rim squeezes that to nothing
            const auto thickness = max(radial, static_cast<Float>(0.125)) * spread;
            const auto along =
                min(tangential * spread, max(thickness, Two<Float>() * vectorization::sqrt(radius * thickness)));
            const auto across =
                yxwz(outwards) * Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            return xy_xy(outwards * Float4(radial * spread), across * Float4(along));
        }
    }

    Float4 environmentCoordinates(
        const EnvironmentProjection projection, const Float4& direction, const Float horizonRadius
    ) noexcept
    {
        switch (projection)
        {
        case EnvironmentProjection::MirrorBall:
            return mirrorBallCoordinates(direction);
        case EnvironmentProjection::AngularMap:
            return angularMapCoordinates(direction);
        case EnvironmentProjection::LatitudeLongitude:
            return latitudeLongitudeCoordinates(direction);
        case EnvironmentProjection::AllSkyFisheye:
            return allSkyFisheyeCoordinates(direction, horizonRadius);
        case EnvironmentProjection::FisheyeDome:
        default:
            return fisheyeDomeCoordinates(direction);
        }
    }

    Float4 environmentFootprint(
        const EnvironmentProjection projection, const Float4& direction, const Float spread, const Float horizonRadius
    ) noexcept
    {
        constexpr auto Least = static_cast<Float>(1e-6);
        const auto coordinates = environmentCoordinates(projection, direction, horizonRadius);
        switch (projection)
        {
        case EnvironmentProjection::MirrorBall:
            {
                // the radius sin(a / 2) / 2 for the angle a to -z
                const auto halfCosine =
                    vectorization::sqrt(max(Half<Float>() * (One<Float>() - z(direction)), Least));
                constexpr auto Quarter = static_cast<Float>(0.25);
                return discFootprint(coordinates, Quarter * halfCosine, Quarter / halfCosine, spread);
            }
        case EnvironmentProjection::AngularMap:
        case EnvironmentProjection::AllSkyFisheye:
            {
                // the radius a constant times the angle to the center's direction, whose sine a radian across it takes
                const auto toCenter = projection == EnvironmentProjection::AngularMap ? -z(direction) : y(direction);
                const auto radial = projection == EnvironmentProjection::AngularMap
                                        ? Half<Float>() * ReciprocalPi<Float>()
                                        : horizonRadius * Two<Float>() * ReciprocalPi<Float>();
                const auto cosine = clamp(toCenter, NegativeOne<Float>(), One<Float>());
                const auto sine = vectorization::sqrt(max(One<Float>() - cosine * cosine, Least));
                const auto angle = max(vectorization::acos(cosine), sine);
                return discFootprint(coordinates, radial, radial * angle / sine, spread);
            }
        case EnvironmentProjection::LatitudeLongitude:
            {
                // a row is a circle of latitude, stretched to the image's width: at the poles by no more than the
                // filter's lookups along a footprint follow
                const auto sine = max(
                    vectorization::sqrt(max(One<Float>() - y(direction) * y(direction), Zero<Float>())),
                    One<Float>() / HDRImage::MaxAnisotropy
                );
                const auto perHalfTurn = spread * ReciprocalPi<Float>();
                return Float4(Half<Float>() * perHalfTurn / sine, Zero<Float>(), Zero<Float>(), perHalfTurn);
            }
        case EnvironmentProjection::FisheyeDome:
        default:
            // the radius sin(a) / 2 for the angle a to the vertical
            return discFootprint(coordinates, Half<Float>() * vectorization::abs(y(direction)), Half<Float>(), spread);
        }
    }
}
