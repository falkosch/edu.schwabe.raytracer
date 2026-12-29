#include "raytracing/shading/fog/FogVolume.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Form.h"
#include "raytracing/shading/fog/FogForm.h"

namespace raytracer
{
    FogVolume::FogVolume() noexcept
        : shape(FogShape::Everywhere), distance(static_cast<Float>(10)), albedo(zeroW(One<Float4>())),
          albedoSpectrum(NoSpectrum), heatShare(Half<Float>()), anisotropy(), center(OneW<Float4>()),
          orientation(Identity<MFloat4x4>()), halfExtents(zeroW(One<Float4>())), softness(), falloffHeight(),
          baseHeight(), wisps(), wispSize(One<Float>()), wispSeed()
    {
    }

    bool FogVolume::isVisible() const noexcept
    {
        return distance > Zero<Float>() && One<Float>() / distance > Zero<Float>()
            && (shape == FogShape::Everywhere || allTrue3(halfExtents > Zero<Float4>()))
            && (shape != FogShape::Form || (form && form->isSolid()));
    }

    bool FogVolume::isSoftEdged() const noexcept
    {
        return softness > Zero<Float>()
            && (shape == FogShape::Box || shape == FogShape::Ellipsoid || (shape == FogShape::Form && formDepth));
    }

    bool FogVolume::isUneven() const noexcept
    {
        return wisps > Zero<Float>() || isSoftEdged();
    }

    std::optional<AxisAlignedBoundingBox> FogVolume::bounds() const noexcept
    {
        if (shape == FogShape::Form)
        {
            return form ? FogForm(*this).boxOf(*this).bounds() : std::nullopt;
        }
        if (shape == FogShape::Everywhere)
        {
            return std::nullopt;
        }
        // how far it reaches along the world's axes: its axes' parts there, one after the other at a box's corners,
        // by the root of their squares on an ellipsoid
        const auto alongX = zeroW(orientation * (OneX<Float4>() * halfExtents));
        const auto alongY = zeroW(orientation * (OneY<Float4>() * halfExtents));
        const auto alongZ = zeroW(orientation * (OneZ<Float4>() * halfExtents));
        const auto reach = shape == FogShape::Ellipsoid
                               ? sqrt(alongX * alongX + alongY * alongY + alongZ * alongZ)
                               : abs(alongX) + abs(alongY) + abs(alongZ);
        return AxisAlignedBoundingBox(center - reach, center + reach);
    }
}
