#include "raytracing/shading/shaders/BumpShader.h"
#include "../../../stdafx.h"

#include <shading/tangent_frame.h>

namespace raytracer
{
    BumpShader::BumpShader(
        std::unique_ptr<const ObjectShader::MaterialShader> heightsIn, const Float scaleIn
    ) noexcept
        : heights(std::move(heightsIn)), gradients(dynamic_cast<const GradientShader*>(heights.get())), scale(scaleIn)
    {
    }

    BumpShader::~BumpShader() = default;

    Float4 BumpShader::sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept
    {
        const auto gradient =
            gradients ? gradients->gradient(object, intersection) : differences(object, intersection);
        const auto normal = intersection.smoothedNormal;
        // a branch: at most hits of diffuse rays the bumps are smaller than the ray, and gone
        if (allTrue(gradient == Zero<Float4>()))
        {
            return normal;
        }
        // the slope along the surface alone tilts it
        const auto rise = zeroW(gradient) * Float4(scale);
        const auto along = rise - normal * dot3v(normal, rise);
        return zeroW(normalize3(normal - along));
    }

    Float4 BumpShader::differences(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        // Half the ray's width to each side, but by no less than what the coordinates' rounding needs: a share of the
        // object's size (its form reaches about 1 in its own space) and of how far away from the origin it is
        constexpr auto LeastShare = static_cast<Float>(1e-3);
        constexpr auto LeastPlace = static_cast<Float>(1e-5);
        const auto size = max3(convert<Float4>(object.getTransform().scale, Zero<Float>()));
        const auto step = max(
            Half<Float>() * intersection.width,
            max(LeastShare * size, LeastPlace * max3(abs(intersection.vertex)))
        );

        const auto surface = object.differentialsAround(intersection);
        const auto heightAt = [&](const Float4& offset)
        {
            auto beside = intersection;
            beside.vertex = intersection.vertex + offset;
            beside.msVertex = intersection.msVertex + object.toObjectSpace(offset);
            const auto coordinates =
                blend<false, true, false, false>(dot3v(surface.uGradient, offset), dot3v(surface.vGradient, offset));
            beside.texCoords =
                intersection.texCoords + blend<false, false, true, true>(coordinates, Zero<Float4>());
            return heights->sample(object, beside);
        };
        const auto frame = shading::tangentFrame(intersection.smoothedNormal);
        const auto slope = [&](const Float4& tangent)
        {
            const auto offset = zeroW(tangent) * Float4(step);
            return zeroW(tangent) * xxxx(heightAt(offset) - heightAt(-offset));
        };
        return (slope(frame.row0) + slope(frame.row1)) / Float4(step + step);
    }

    Float BumpShader::hiddenSlopes(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        return gradients ? scale * scale * gradients->hiddenSlopes(object, intersection) : Zero<Float>();
    }

    bool BumpShader::samplesImage() const noexcept
    {
        return heights->samplesImage();
    }

    bool BumpShader::takesWidth() const noexcept
    {
        // (the differences' step)
        return !gradients || heights->takesWidth();
    }
}
