#include "raytracing/shading/sky/AirPath.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/air_depth.h"

namespace raytracer::sky
{
    AirPath::AirPath(const Float4& direction, const Float4& fromIn, const Float endIn) noexcept
        : way(direction), from(zeroW(max(fromIn, Float4(
              -Never, Zero<Float>(), -Never, Zero<Float>()
          )))),
          bend(max(One<Float>() - y(direction) * y(direction), Zero<Float>()) / (Two<Float>() * PlanetRadius)),
          end(endIn)
    {
        if (!(end < Never))
        {
            end = y(way) < Zero<Float>() && !(y(from) > Zero<Float>()) ? Zero<Float>() : fallsTo(Zero<Float>());
        }
    }

    const Float4& AirPath::direction() const noexcept
    {
        return way;
    }

    const Float4& AirPath::start() const noexcept
    {
        return from;
    }

    Float AirPath::startHeight() const noexcept
    {
        return y(from);
    }

    Float AirPath::length() const noexcept
    {
        return end;
    }

    Float AirPath::heightAt(const Float distance) const noexcept
    {
        return y(from) + distance * (y(way) + distance * bend);
    }

    Float AirPath::sineAt(const Float distance) const noexcept
    {
        return min(y(way) + Two<Float>() * bend * distance, One<Float>());
    }

    Float4 AirPath::upAt(const Float distance) const noexcept
    {
        return normalize3(OneY<Float4>() * Float4(PlanetRadius) + from + way * Float4(distance));
    }

    Float3x8 AirPath::placesAt(const Float8& distances) const noexcept
    {
        return Float3x8(
            multiplyAdd(distances, Float8(x(way)), Float8(x(from))),
            multiplyAdd(distances, Float8(y(way)) + distances * Float8(bend), Float8(y(from))),
            multiplyAdd(distances, Float8(z(way)), Float8(z(from)))
        );
    }

    Float AirPath::fallsTo(const Float height) const noexcept
    {
        const auto below = y(from) - height;
        const auto squared = y(way) * y(way) - static_cast<Float>(4) * bend * below;
        if (!(y(way) < Zero<Float>()) || !(below > Zero<Float>()) || squared < Zero<Float>())
        {
            return Never;
        }
        return Two<Float>() * below / (vectorization::sqrt(squared) - y(way));
    }

    Float AirPath::risesTo(const Float height) const noexcept
    {
        const auto above = height - y(from);
        const auto squared = y(way) * y(way) + static_cast<Float>(4) * bend * above;
        if (above < Zero<Float>() || (y(way) < Zero<Float>() && !(above > Zero<Float>())))
        {
            // down below it, and up again
            return y(way) < Zero<Float>() && squared >= Zero<Float>() && bend > Zero<Float>()
                       ? (vectorization::sqrt(squared) - y(way)) / (Two<Float>() * bend)
                       : Never;
        }
        const auto sum = y(way) + vectorization::sqrt(squared);
        return sum > Zero<Float>() ? Two<Float>() * above / sum : above > Zero<Float>() ? Never : Zero<Float>();
    }
}
