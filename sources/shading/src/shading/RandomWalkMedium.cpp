#include "shading/RandomWalkMedium.h"

#include <limits>

namespace shading
{
    namespace
    {
        // the least single-scattering albedo a walk takes
        constexpr auto MinAlpha = static_cast<Float>(0.2);
        constexpr auto MaxAlpha = static_cast<Float>(0.999999);
    }

    RandomWalkMedium::RandomWalkMedium(
        const Float8& albedo, const Float8& meanFreePaths, const Float anisotropy
    ) noexcept
        : anisotropy(anisotropy)
    {
        const auto scattering = meanFreePaths > Zero<Float8>();
        sigmaT = select(
            scattering, One<Float8>() / select(scattering, meanFreePaths, One<Float8>()), Zero<Float8>()
        );

        // van de Hulst: s = 4.20863 A - sqrt(9.59217 + 41.6808 A + 17.7126 A^2) + 4.09712, alpha' = 1 - s^2 for an
        // isotropic medium, alpha = (1 - s^2) / (1 - g s^2) for the anisotropic one similar to it
        const auto A = clamp(albedo, Zero<Float8>(), One<Float8>());
        const auto root = sqrt(
            multiplyAdd(
                multiplyAdd(Float8(static_cast<Float>(17.7126)), A, Float8(static_cast<Float>(41.6808))), A,
                Float8(static_cast<Float>(9.59217))
            )
        );

        // (a black medium that scatters all forwards, g = 1, has s = 1: no albedo)
        const auto s2 = sqr(
            multiplyAdd(Float8(static_cast<Float>(4.20863)), A, Float8(static_cast<Float>(4.09712))) - root);
        const auto divisor = negativeMultiplyAdd(Float8(anisotropy), s2, One<Float8>());
        const auto finite = divisor > Zero<Float8>();
        const auto alpha = clamp(
            select(finite, (One<Float8>() - s2) / select(finite, divisor, One<Float8>()), Zero<Float8>()),
            Zero<Float8>(), Float8(MaxAlpha)
        );
        const auto raised = max(alpha, Float8(MinAlpha));
        sigmaS = sigmaT * raised;
        entryThroughput = select(scattering, alpha / raised, Zero<Float8>());
    }

    RandomWalkMedium RandomWalkMedium::reduced() const noexcept
    {
        auto medium = *this;
        if (anisotropy == Zero<Float>())
        {
            return medium;
        }
        medium.sigmaS = sigmaS * Float8(One<Float>() - anisotropy);
        medium.sigmaT = sigmaT - sigmaS + medium.sigmaS;
        medium.anisotropy = Zero<Float>();
        return medium;
    }

    bool RandomWalkMedium::scatters() const noexcept
    {
        return horizontalSum(sigmaS * entryThroughput) > Zero<Float>();
    }

    ASizeT RandomWalkMedium::pickLane(const Float8& throughput, const Float xiLane, Float8& lanePicks) const noexcept
    {
        // the picks by the throughput times alpha: sigma_s / sigma_t
        const auto extinct = sigmaT > Zero<Float8>();
        const auto weights = select(
            extinct, max(throughput, Zero<Float8>()) * sigmaS / select(extinct, sigmaT, One<Float8>()), Zero<Float8>()
        );
        const auto sum = horizontalSum(weights);
        if (!(sum > Zero<Float>()))
        {
            lanePicks = Zero<Float8>();
            return Float8::SIZE;
        }
        lanePicks = weights / Float8(sum);
        // the lane the running sum of the picks reaches xiLane in (the last one with a pick, by rounding)
        alignas(YMM_ALIGNMENT) Float picks[Float8::SIZE];
        store(lanePicks, picks);
        auto picked = Float8::SIZE;
        auto running = Zero<Float>();
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            if (!(picks[lane] > Zero<Float>()))
            {
                continue;
            }
            picked = lane;
            running += picks[lane];
            if (xiLane < running)
            {
                break;
            }
        }
        return picked;
    }

    Float RandomWalkMedium::sampleDistance(
        const Float8& throughput, const Float xiLane, const Float xiDistance, Float8& lanePicks
    ) const noexcept
    {
        const auto lane = pickLane(throughput, xiLane, lanePicks);
        if (lane >= Float8::SIZE)
        {
            return std::numeric_limits<Float>::infinity();
        }
        return -vectorization::log(max(One<Float>() - xiDistance, std::numeric_limits<Float>::min()))
            / sigmaT[lane];
    }

    Float8 RandomWalkMedium::scatteringWeight(const Float distance, const Float8& lanePicks) const noexcept
    {
        const auto transmittance = exp(sigmaT * Float8(-distance));
        const auto density = horizontalSum(lanePicks * sigmaT * transmittance);
        return density > Zero<Float>() ? sigmaS * transmittance / Float8(density) : Zero<Float8>();
    }

    Float8 RandomWalkMedium::boundaryWeight(const Float distance, const Float8& lanePicks) const noexcept
    {
        const auto transmittance = exp(sigmaT * Float8(-distance));
        const auto density = horizontalSum(lanePicks * transmittance);
        return density > Zero<Float>() ? transmittance / Float8(density) : Zero<Float8>();
    }
}
