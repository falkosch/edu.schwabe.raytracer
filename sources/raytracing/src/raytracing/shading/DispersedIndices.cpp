#include "raytracing/shading/DispersedIndices.h"
#include "../../stdafx.h"

namespace raytracer
{
    DispersedIndices DispersedIndices::of(const spectral::SpectralVector& indices, const bool leaving) noexcept
    {
        const auto reciprocals = One<spectral::SpectralVector>() / indices;
        const auto out = spectral::SpectralVector(static_cast<Float>(leaving)) > Zero<spectral::SpectralVector>();
        return {select(out, indices, reciprocals), select(out, reciprocals, indices)};
    }

    UInt_32 DispersedIndices::refractingLanes(const Float cosine) const noexcept
    {
        const auto sinSquared = spectral::SpectralVector(One<Float>() - cosine * cosine);
        const auto cosSquaredT = One<spectral::SpectralVector>() - itoT * itoT * sinSquared;
        constexpr UInt_32 AllLanes = 0xffu;
        return ~static_cast<UInt_32>(isNegative(cosSquaredT)) & AllLanes;
    }
}
