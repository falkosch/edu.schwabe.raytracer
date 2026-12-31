#include "raytracing/geometry/forms/tree/lane_directions.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The square of the length below which a vector tells no direction
        constexpr auto NoLength = static_cast<Float>(1e-6);
    }

    Float3x8 across(const Float3x8& vectors, const Float3x8& directions, const Float3x8& others) noexcept
    {
        const auto part = vectors - directions * dot(vectors, directions);
        const auto squared = dot(part, part);
        const auto tells = squared > Float8(NoLength);
        return select(tells, part / sqrt(select(tells, squared, One<Float8>())), others);
    }

    Float3x8 bent(const Float3x8& directions, const Float bend) noexcept
    {
        const auto towards = Float3x8(
            Zero<Float8>(), Float8(bend < Zero<Float>() ? NegativeOne<Float>() : One<Float>()), Zero<Float8>()
        );
        const auto side = across(towards, directions, Zero<Float3x8>());
        Float8 sines;
        Float8 cosines;
        sincos(
            Float8(std::abs(bend)) * atan2(dot(towards, directions), dot(towards, side)), sines, cosines
        );
        // (a direction that points there has no side to turn to: its angle is 0, or pi with a sine that counts not)
        const auto turned = directions * cosines + side * sines;
        return select(dot(side, side) > Zero<Float8>(), turned, directions);
    }
}
