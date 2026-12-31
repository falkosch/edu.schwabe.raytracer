#pragma once

#include "../../common/noise/OctaveNoise.h"
#include "WaterWaves.h"

#include <vectorization.h>

#include <array>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // The foam of waves that break (whitecaps): where a crest's water crowds by more than it can bear, it tumbles and
    // takes air along (the Jacobian of the waves' sway below a threshold: Dupuy and Bruneton 2012, "Real-time Animation
    // and Rendering of Ocean Whitecaps"). The water that has broken keeps its foam for some seconds, while the crest
    // runs on: it trails behind. How much of the sea it covers follows from the wind (Callaghan et al. 2008), none
    // below 3.7 m/s: the threshold is set to give that. As lace: the thinner, the more holes
    class WaterFoam
    {
    public:
        // Of the waves under the wind (m/s, 10 m above the water)
        WaterFoam(std::shared_ptr<const WaterWaves> waves, Float wind);

        // Whether there is any
        [[nodiscard]] bool any() const noexcept;

        // The share of a place of the scene that it covers, seen by a ray that is as wide there (the scene's units)
        [[nodiscard]] Float coverageAt(const Float4& point, Float width) const noexcept;

        // The share of the open sea that whitecaps cover under a wind (m/s)
        [[nodiscard]] static Float_64 coverageUnder(Float_64 wind) noexcept;

    private:
        // The share of the lace's places that have a higher ridge than the noise's value: even from 0 to 1
        [[nodiscard]] Float higherThan(Float noise) const noexcept;

        // How much foam the water from a place of still water carries, 0 to 1, with the lace's holes left out
        [[nodiscard]] Float amountAt(const Float4& rest, Float width) const noexcept;

        std::shared_ptr<const WaterWaves> waves;
        OctaveNoise lace;
        Float lacePerUnit{};
        // the noise's values that the shares of its places (WaterFoam.cpp's Shares) lie above
        std::array<Float, 16> ridges{};
        // how much its area shrinks as the water breaks, and the spread of that around none with the edge's
        Float breaking{};
        Float spread{};
        // how many times more foam there is than what breaks now
        Float trailing{One<Float>()};
        bool present{};
    };
}
