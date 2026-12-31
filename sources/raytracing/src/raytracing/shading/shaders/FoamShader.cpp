#include "raytracing/shading/shaders/FoamShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    FoamShader::FoamShader(
        std::unique_ptr<const ObjectShader::MaterialShader> waterIn, std::shared_ptr<const WaterFoam> foamIn,
        const Float4& valueIn
    ) noexcept
        : water(std::move(waterIn)), foam(std::move(foamIn)), value(valueIn)
    {
    }

    FoamShader::~FoamShader() = default;

    Float4 FoamShader::sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept
    {
        const auto ofWater = water->sample(object, intersection);
        // a branch: the walls of a pool, and the place of most hits is without any
        constexpr auto Level = static_cast<Float>(0.5);
        const auto covered = y(intersection.smoothedNormal) > Level
                                 ? foam->coverageAt(intersection.vertex, intersection.width)
                                 : Zero<Float>();
        return covered > Zero<Float>() ? multiplyAdd(value - ofWater, Float4(covered), ofWater) : ofWater;
    }

    bool FoamShader::samplesImage() const noexcept
    {
        return water->samplesImage();
    }

    bool FoamShader::takesWidth() const noexcept
    {
        return true;
    }
}
