#pragma once

#include "../water/WaterWaves.h"
#include "GradientShader.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // The heights of water under a wind (WaterWaves) as a channel, for bumps (BumpShader with the scale 1): in lengths
    // of the scene and at its places, whatever the object's are, so that all water of a scene is one. They lie on what
    // faces up, by its slope: a pool's walls have none
    class WaterWavesShader final : public GradientShader
    {
    public:
        explicit WaterWavesShader(const WaveConditions& conditions);
        // Those of water that others share (WavyForm, WaterFoam)
        explicit WaterWavesShader(std::shared_ptr<const WaterWaves> waves) noexcept;

        // The height as a grey
        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] Float4
        gradient(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] Float
        hiddenSlopes(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] bool takesWidth() const noexcept override;

        [[nodiscard]] const WaterWaves& getWaves() const noexcept;

    private:
        std::shared_ptr<const WaterWaves> waves;
    };
}
