#include "raytracing/shading/ShapeLightGeometry.h"
#include "../../stdafx.h"

namespace raytracer
{
    ShapeLightGeometry::ShapeLightGeometry() noexcept
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), radius(static_cast<Float>(0.1)),
          halfLength(Zero<Float>()), kind(ShapeLightKind::Disc), twoSided(false)
    {
    }

    Float ShapeLightGeometry::emittingArea() const noexcept
    {
        // (disc, tube) at once: pi r^2 per side, 2 pi r (2 h + r); a rectangle's sides 2 r by 2 h, an ellipse's half
        // axes r and h
        const auto sides = select(twoSided, Two<Float4>(), One<Float4>());
        if (kind == ShapeLightKind::Rectangle || kind == ShapeLightKind::Ellipse)
        {
            const auto perHalves = kind == ShapeLightKind::Rectangle ? static_cast<Float>(4) : Pi<Float>();
            return x(sides) * perHalves * radius * halfLength;
        }
        const auto discs = Float4(Pi<Float>() * radius * radius) * sides;
        const auto tube = Float4(Two<Float>() * Pi<Float>() * radius * (Two<Float>() * halfLength + radius));
        return x(select(kind == ShapeLightKind::Disc, discs, tube));
    }

    Float4 ShapeLightGeometry::longestHalfExtent() const noexcept
    {
        if (kind == ShapeLightKind::Rectangle || kind == ShapeLightKind::Ellipse)
        {
            return halfLength > radius ? tangentV * Float4(halfLength) : tangentU * Float4(radius);
        }
        return kind == ShapeLightKind::Tube ? axis * Float4(halfLength) : tangentU * Float4(radius);
    }

    Float ShapeLightGeometry::boundingRadius() const noexcept
    {
        if (kind == ShapeLightKind::Disc || kind == ShapeLightKind::Ellipse)
        {
            return kind == ShapeLightKind::Disc ? radius : max(radius, halfLength);
        }
        return vectorization::sqrt(sqr(radius) + sqr(halfLength));
    }

    Float8 ShapeLightGeometry::tubeEntries(const Float4& fromCenter, const Float3x8& directions) const noexcept
    {
        // along the axis and across it: the side's quadratic |across + t d_across|^2 = r^2 (its entering root), the
        // caps' planes at +-halfLength (the one the ray meets first from outside)
        const auto axis3 = convert<Float3>(axis);
        const auto alongAxis = dot3v(fromCenter, axis);
        const auto along = Float8(x(alongAxis));
        const auto across = Float3x8(convert<Float3>(fromCenter - axis * alongAxis));
        const auto directionsAlong = dot(directions, axis3);
        const auto directionsAcross = directions - Float3x8(axis3) * directionsAlong;
        const auto a = dot(directionsAcross, directionsAcross);
        const auto b = Two<Float8>() * dot(across, directionsAcross);
        const auto c = dot(across, across) - Float8(radius * radius);
        const auto discriminants = b * b - Float8(static_cast<Float>(4)) * a * c;
        const auto side = (-b - vectorization::sqrt(max(discriminants, Zero<Float8>()))) / (Two<Float8>() * a);
        const auto halfLengths = Float8(halfLength);
        const auto sideHits = (discriminants >= Zero<Float8>()) & (side > Zero<Float8>())
            & (vectorization::abs(multiplyAdd(directionsAlong, side, along)) <= halfLengths);
        const auto capHeights = select(along > Zero<Float8>(), halfLengths, -halfLengths);
        const auto cap = (capHeights - along) / directionsAlong;
        const auto capPoints = multiplyAdd(directionsAcross, cap, across);
        const auto capHits = (cap > Zero<Float8>()) & (dot(capPoints, capPoints) <= Float8(radius * radius))
            & (vectorization::abs(along) >= halfLengths);
        return min(select(sideHits, side, Infinity<Float8>()), select(capHits, cap, Infinity<Float8>()));
    }

    bool ShapeLightGeometry::glowsAt(const Float4& fromCenter, const Float4& direction, const Float tolerance) const
        noexcept
    {
        const auto along = dot3(fromCenter, axis);
        if (kind == ShapeLightKind::Rectangle || kind == ShapeLightKind::Ellipse)
        {
            // in its plane, within its sides or its outline: the offsets along the axis, u and v at once, per their
            // reaches
            const auto offsets = MFloat4x4(axis, tangentU, tangentV, Zero<Float4>()) * zeroW(fromCenter);
            const auto reaches = Float4(tolerance, radius + tolerance, halfLength + tolerance, One<Float>());
            const auto relative = abs(offsets / reaches);
            const auto across = blend<true, false, false, false>(relative, Zero<Float4>());
            const auto within = kind == ShapeLightKind::Rectangle ? !anyTrue3(relative > One<Float4>())
                                                                   : x(relative) <= One<Float>()
                                                                         && dot3(across, across) <= One<Float>();
            return within && (twoSided || dot3(direction, axis) < Zero<Float>());
        }
        const auto across = length3(fromCenter - axis * Float4(along));
        if (kind == ShapeLightKind::Disc)
        {
            // in its plane, within its radius; from the front unless it glows from both sides
            return vectorization::abs(along) <= tolerance && across <= radius + tolerance
                && (twoSided || dot3(direction, axis) < Zero<Float>());
        }
        // on the side or on a cap
        const auto onSide = vectorization::abs(across - radius) <= tolerance && vectorization::abs(along) <= halfLength + tolerance;
        const auto onCap = vectorization::abs(vectorization::abs(along) - halfLength) <= tolerance
            && across <= radius + tolerance;
        return onSide || onCap;
    }
}
