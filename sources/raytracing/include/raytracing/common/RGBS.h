#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct [[nodiscard]] RGBS
    {
        Float4 value;

        RGBS() noexcept;

        RGBS(const Float4& v) noexcept;

        RGBS(Float r, Float g, Float b) noexcept;

        [[nodiscard]] Float4 rgb() const noexcept;

        RGBS operator+(const RGBS& other) const noexcept;

        RGBS operator-(const RGBS& other) const noexcept;

        RGBS operator*(const RGBS& other) const noexcept;

        RGBS operator*(Float scalar) const noexcept;

        RGBS operator/(const RGBS& other) const noexcept;

        RGBS& operator+=(const RGBS& other) noexcept;

        RGBS& operator-=(const RGBS& other) noexcept;

        RGBS& operator*=(const RGBS& other) noexcept;

        RGBS& operator*=(Float scalar) noexcept;

        RGBS& operator/=(const RGBS& other) noexcept;

        [[nodiscard]] bool operator==(const RGBS& other) const noexcept;

        [[nodiscard]] bool operator!=(const RGBS& other) const noexcept;
    };

    RGBS operator*(Float scalar, const RGBS& rgbs) noexcept;
}

namespace vectorization
{
    // Black, white and the grey between them (w 0)
    template <>
    raytracer::RGBS Zero<raytracer::RGBS>() noexcept;

    template <>
    raytracer::RGBS One<raytracer::RGBS>() noexcept;

    template <>
    raytracer::RGBS Half<raytracer::RGBS>() noexcept;
}
