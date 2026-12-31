#include "scenemodel/TreeChances.h"
#include "../stdafx.h"

#include "scenemodel/random_share.h"

#include <cmath>

namespace scenemodel
{
    TreeChances TreeChances::of(const UInt_32 seed) noexcept
    {
        // Roots that reach from shallow, wet to deep ground, and trunks of which a few are hollow: so wide that in a
        // storm about a third of those that fall break, as Krisans et al. 2020 found for birches (16 of 42)
        constexpr auto LeastHold = static_cast<Float>(0.6);
        constexpr auto HoldRange = static_cast<Float>(6.7);
        constexpr auto MostStrength = static_cast<Float>(1.15);
        constexpr auto Hollow = static_cast<Float>(0.95);
        constexpr auto Gusts = static_cast<Float>(0.15);
        const auto rot = randomShare(seed, One<UInt_32>());
        TreeChances chances;
        chances.seed = seed;
        chances.hold = LeastHold * vectorization::pow(HoldRange, randomShare(seed, Zero<UInt_32>()));
        chances.strength = MostStrength - Hollow * rot * rot * rot;
        chances.wind = One<Float>() + Gusts * (Two<Float>() * randomShare(seed, 2u) - One<Float>());
        return chances;
    }
}
