#include "raytracing/common/RGBS.h"
#include "../../stdafx.h"

namespace raytracer
{
    RGBS::RGBS() noexcept : value()
    {
    }

    RGBS::RGBS(const Float4& v) noexcept : value(v)
    {
    }

    RGBS::RGBS(const Float r, const Float g, const Float b) noexcept : value(r, g, b, Zero<Float>())
    {
    }

    Float4 RGBS::rgb() const noexcept
    {
        return zeroW(value);
    }

    RGBS RGBS::operator+(const RGBS& other) const noexcept
    {
        return {value + other.value};
    }

    RGBS RGBS::operator-(const RGBS& other) const noexcept
    {
        return {value - other.value};
    }

    RGBS RGBS::operator*(const RGBS& other) const noexcept
    {
        return {value * other.value};
    }

    RGBS RGBS::operator*(const Float scalar) const noexcept
    {
        return {value * scalar};
    }

    RGBS RGBS::operator/(const RGBS& other) const noexcept
    {
        return {value / other.value};
    }

    RGBS& RGBS::operator+=(const RGBS& other) noexcept
    {
        value = value + other.value;
        return *this;
    }

    RGBS& RGBS::operator-=(const RGBS& other) noexcept
    {
        value = value - other.value;
        return *this;
    }

    RGBS& RGBS::operator*=(const RGBS& other) noexcept
    {
        value = value * other.value;
        return *this;
    }

    RGBS& RGBS::operator*=(const Float scalar) noexcept
    {
        value = value * scalar;
        return *this;
    }

    RGBS& RGBS::operator/=(const RGBS& other) noexcept
    {
        value = value / other.value;
        return *this;
    }

    bool RGBS::operator==(const RGBS& other) const noexcept
    {
        return allTrue(value == other.value);
    }

    bool RGBS::operator!=(const RGBS& other) const noexcept
    {
        return !allTrue(value == other.value);
    }

    RGBS operator*(const Float scalar, const RGBS& rgbs) noexcept
    {
        return {scalar * rgbs.value};
    }
}

namespace vectorization
{
    template <>
    raytracer::RGBS Zero<raytracer::RGBS>() noexcept
    {
        return {Zero<Float4>()};
    }

    template <>
    raytracer::RGBS One<raytracer::RGBS>() noexcept
    {
        return {zeroW(One<Float4>())};
    }

    template <>
    raytracer::RGBS Half<raytracer::RGBS>() noexcept
    {
        return {zeroW(Half<Float4>())};
    }
}
