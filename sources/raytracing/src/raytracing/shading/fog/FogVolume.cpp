#include "raytracing/shading/fog/FogVolume.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Form.h"

namespace raytracer
{
    FogVolume::FogVolume() noexcept
        : shape(FogShape::Everywhere), distance(static_cast<Float>(10)), albedo(zeroW(One<Float4>())),
          albedoSpectrum(NoSpectrum), anisotropy(), center(OneW<Float4>()), orientation(Identity<MFloat4x4>()),
          halfExtents(zeroW(One<Float4>())), softness(), falloffHeight(), baseHeight(), wisps(),
          wispSize(One<Float>()), wispSeed()
    {
    }

    bool FogVolume::isVisible() const noexcept
    {
        return distance > Zero<Float>() && One<Float>() / distance > Zero<Float>()
            && (shape == FogShape::Everywhere || allTrue3(halfExtents > Zero<Float4>()))
            && (shape != FogShape::Form || (form && form->isSolid()));
    }

    bool FogVolume::isUneven() const noexcept
    {
        return wisps > Zero<Float>()
            || (softness > Zero<Float>() && (shape == FogShape::Box || shape == FogShape::Ellipsoid));
    }
}
