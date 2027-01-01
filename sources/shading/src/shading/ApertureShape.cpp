#include "shading/ApertureShape.h"

#include <cmath>

namespace shading
{
    namespace
    {
        constexpr UInt_32 FewestBlades = 3;
    }

    ApertureShape::ApertureShape(const UInt_32 blades, const Float rotation) : bladeCount(Zero<Float4>())
    {
        if (blades < FewestBlades)
        {
            return;
        }
        bladeCount = Float4(static_cast<Float>(blades));
        outline.reserve(blades + One<UInt_32>());
        for (auto corner = Zero<UInt_32>(); corner <= blades; ++corner)
        {
            // (the last is the first again, bit for bit)
            const auto angle = static_cast<double>(rotation)
                + 2.0 * 3.14159265358979323846 * static_cast<double>(corner % blades) / static_cast<double>(blades);
            outline.emplace_back(
                static_cast<Float>(std::cos(angle)), static_cast<Float>(std::sin(angle)), Zero<Float>(),
                Zero<Float>()
            );
        }
    }

    bool ApertureShape::isRound() const noexcept
    {
        return outline.empty();
    }

    UInt_32 ApertureShape::blades() const noexcept
    {
        return outline.empty() ? Zero<UInt_32>() : static_cast<UInt_32>(outline.size() - One<std::size_t>());
    }

    const std::vector<Float4, AlignedAllocator<Float4>>& ApertureShape::corners() const noexcept
    {
        return outline;
    }

    Float ApertureShape::area() const noexcept
    {
        if (outline.empty())
        {
            return Pi<Float>();
        }
        // n triangles between the middle and two corners a turn / n apart
        const auto count = static_cast<double>(blades());
        return static_cast<Float>(0.5 * count * std::sin(2.0 * 3.14159265358979323846 / count));
    }

    Float4 ApertureShape::point(const Float4& xi) const noexcept
    {
        // the concentric mapping, as sampleLambert's: the coordinate of the larger magnitude is the radius, the other
        // one's ratio to it turns the angle within its quarter
        const auto square = multiplyAdd(xi, Two<Float4>(), NegativeOne<Float4>());
        const auto a = xxxx(square);
        const auto b = yyyy(square);
        const auto aWider = abs(a) > abs(b);
        const auto radius = select(aWider, a, b);
        // the center (a = b = 0) has the radius 0 and any angle
        const auto ratio = select(aWider, b, a) / select(radius == Zero<Float4>(), One<Float4>(), radius);
        if (outline.empty())
        {
            const auto quarterPi = Half<Float4>() * Half<Float4>() * Pi<Float4>();
            const auto halfPi = quarterPi + quarterPi;
            const auto phi = select(aWider, quarterPi * ratio, negativeMultiplyAdd(quarterPi, ratio, halfPi));
            Float4 sinPhi, cosPhi;
            sincos(phi, sinPhi, cosPhi);
            return xy_zw(radius * blend<false, true, false, false>(cosPhi, sinPhi), Zero<Float4>());
        }

        // The angle in eighths of a turn, from -1 to 7: the ratio around +x or 2 less the ratio around +y, and half a
        // turn on for a radius below 0. The outline's edges share the turn evenly, and the place on an edge is the
        // share of its part of the turn: each edge's triangle to the middle gets the numbers of its share of the
        // area, evenly, and neighbouring triangles meet in the same points (no jump).
        const auto four = Two<Float4>() + Two<Float4>();
        const auto eighths = select(aWider, ratio, Two<Float4>() - ratio)
            + select(radius < Zero<Float4>(), four, Zero<Float4>());
        const auto turned = eighths * bladeCount / (four + four);
        const auto place = select(turned < Zero<Float4>(), turned + bladeCount, turned);
        const auto edge = min(floor(place), bladeCount - One<Float4>());
        const auto index = static_cast<std::size_t>(x(edge));
        const auto& from = outline[index];
        return abs(radius) * multiplyAdd(outline[index + One<std::size_t>()] - from, place - edge, from);
    }
}
