#include "raytracing/shading/shaders/SolidNoiseShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // Features per length along the axes of the object's space
        [[nodiscard]] Float4 perUnitOf(const ObjectShader& object, const Float4& perSize) noexcept
        {
            return convert<Float4>(object.getTransform().scale, Zero<Float>()) * perSize;
        }
    }

    SolidNoiseShader::SolidNoiseShader(const Float3& sizes, const OctaveNoise& noiseIn) noexcept
        : noise(noiseIn), perSize(zeroW(One<Float4>() / convert<Float4>(sizes, One<Float>()))),
          perSmallest(max3(perSize))
    {
    }

    Float4 SolidNoiseShader::sample(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        const auto value = noise.at(
            intersection.msVertex * perUnitOf(object, perSize), intersection.width * perSmallest
        );
        return oneW(clamp(wwww(value) + Half<Float4>(), Zero<Float4>(), One<Float4>()));
    }

    Float4 SolidNoiseShader::gradient(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        // a branch: at most hits of diffuse rays, whose cones are wide, no noise is left
        const auto width = intersection.width * perSmallest;
        if (!(width < OctaveNoise::VanishingWidth))
        {
            return Zero<Float4>();
        }
        const auto perUnit = perUnitOf(object, perSize);
        return object.toSceneGradient(zeroW(noise.at(intersection.msVertex * perUnit, width)) * perUnit);
    }

    bool SolidNoiseShader::takesWidth() const noexcept
    {
        return true;
    }
}
