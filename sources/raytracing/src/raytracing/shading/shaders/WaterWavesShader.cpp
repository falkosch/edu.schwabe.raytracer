#include "raytracing/shading/shaders/WaterWavesShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // How level a surface is: 1 where it faces up, 0 for walls and what faces down
        [[nodiscard]] Float4 levelness(const FacetIntersection& intersection) noexcept
        {
            return max(yyyy(intersection.smoothedNormal), Zero<Float4>());
        }
    }

    WaterWavesShader::WaterWavesShader(const WaveConditions& conditions)
        : WaterWavesShader(std::make_shared<const WaterWaves>(conditions))
    {
    }

    WaterWavesShader::WaterWavesShader(std::shared_ptr<const WaterWaves> wavesIn) noexcept
        : waves(std::move(wavesIn))
    {
    }

    Float4 WaterWavesShader::sample(const ObjectShader&, const FacetIntersection& intersection) const noexcept
    {
        return oneW(wwww(waves->at(intersection.vertex, intersection.width)));
    }

    Float4 WaterWavesShader::gradient(const ObjectShader&, const FacetIntersection& intersection) const noexcept
    {
        return zeroW(waves->at(intersection.vertex, intersection.width)) * levelness(intersection);
    }

    Float WaterWavesShader::hiddenSlopes(const ObjectShader&, const FacetIntersection& intersection) const noexcept
    {
        const auto level = x(levelness(intersection));
        return level * level * waves->hiddenSlopes(intersection.width);
    }

    bool WaterWavesShader::takesWidth() const noexcept
    {
        return true;
    }

    const WaterWaves& WaterWavesShader::getWaves() const noexcept
    {
        return *waves;
    }
}
