#include "shading/DwivediGuide.h"

#include <limits>

namespace shading
{
    namespace
    {
        // the least diffusion length: at 1 (no scattering) a step along the axis would never end
        constexpr auto MinLength = static_cast<Float>(1.001);
    }

    DwivediGuide::DwivediGuide(const RandomWalkMedium& medium) noexcept
        : sigmaT(medium.sigmaT), scattering((medium.sigmaT > Zero<Float8>()) & (medium.sigmaS > Zero<Float8>()))
    {
        const auto alpha = select(
            scattering, min(medium.sigmaS / select(scattering, medium.sigmaT, One<Float8>()), One<Float8>()),
            Half<Float8>()
        );
        // nu = 1 / sqrt(1 - alpha^(2.44294 - 0.0215813 alpha + 0.578637 / alpha))
        const auto exponent = negativeMultiplyAdd(Float8(static_cast<Float>(0.0215813)), alpha,
                                                  Float8(static_cast<Float>(2.44294)))
            + Float8(static_cast<Float>(0.578637)) / alpha;
        const auto power = exp(exponent * log(alpha));
        const auto remainder = max(One<Float8>() - power, Float8(std::numeric_limits<Float>::min()));
        // (an albedo of 1 has no finite length: the longest that still gives nu - 1 its digits)
        lengths = clamp(One<Float8>() / sqrt(remainder), Float8(MinLength), Float8(static_cast<Float>(1024)));
        logs = log((lengths + One<Float8>()) / (lengths - One<Float8>()));
    }

    Float DwivediGuide::sampleCosine(const ASizeT lane, const Float xi) const noexcept
    {
        // the inverse of the distribution: nu - (nu + 1) e^(-xi ln((nu + 1) / (nu - 1)))
        const auto nu = lengths[lane];
        return clamp(
            nu - (nu + One<Float>()) * vectorization::exp(-xi * logs[lane]), NegativeOne<Float>(), One<Float>()
        );
    }

    Float DwivediGuide::extinction(const ASizeT lane, const Float cosine) const noexcept
    {
        return sigmaT[lane] * (One<Float>() - cosine / lengths[lane]);
    }

    Float8 DwivediGuide::density(const Float cosine, const Float distance, const bool scatters) const noexcept
    {
        const auto stretched = sigmaT * (One<Float8>() - Float8(cosine) / lengths);
        const auto reached = exp(stretched * Float8(-distance));
        const auto direction = One<Float8>() / (Float8(Two<Float>() * Pi<Float>()) * (lengths - Float8(cosine)) * logs);
        return select(scattering, direction * (scatters ? stretched * reached : reached), Zero<Float8>());
    }

    Float DwivediGuide::slowestDecay() const noexcept
    {
        return x1(minv(select(scattering, sigmaT / lengths, Float8(std::numeric_limits<Float>::infinity()))));
    }
}
