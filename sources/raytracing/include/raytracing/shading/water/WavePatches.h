#pragma once

#include "SharedTiles.h"
#include "WavePatch.h"
#include "WaterWaves.h"

#include <vectorization.h>

#include <array>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // The waves of some water over its still surface as patches of samples, by levels of detail: what the lights'
    // caustics below it are made of (CausticNet), for all lights and depths the same
    class WavePatches final
    {
    public:
        // From cells of 2 mm on, each level's twice as wide
        static constexpr ASizeT Levels = 21;

        explicit WavePatches(std::shared_ptr<const WaterWaves> waves) noexcept;

        [[nodiscard]] const std::shared_ptr<const WaterWaves>& getWaves() const noexcept;

        // The edge of a level's cells (the scene's units)
        [[nodiscard]] Float cellOf(ASizeT level) const noexcept;

        // The width that a level has the waves of (WaterWaves): shorter ones than its cells can carry are left out
        [[nodiscard]] Float widthOf(ASizeT level) const noexcept;

        // The patch from the cell (x, z) times WavePatch::Cells on
        [[nodiscard]] const WavePatch& at(ASizeT level, Int_32 x, Int_32 z) noexcept;

        // How many patches there are
        [[nodiscard]] ASizeT size() const noexcept;

    private:
        void fill(ASizeT level, Int_32 x, Int_32 z, WavePatch& patch) const noexcept;

        std::shared_ptr<const WaterWaves> waves;
        std::array<Float, Levels> cells;
        SharedTiles<WavePatch> patches;
    };
}
