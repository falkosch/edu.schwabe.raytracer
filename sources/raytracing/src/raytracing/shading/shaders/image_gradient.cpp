#include "raytracing/shading/shaders/image_gradient.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float4 imageGradient(
        const HDRImage& image, const TextureWrap wrap, const Float4& weights, const ObjectShader& object,
        const FacetIntersection& intersection
    ) noexcept
    {
        // the footprint's diameters are (u1, v1) and (u2, v2): half of the longer reach along each axis, u in x, v in y
        const auto& footprint = intersection.textureFootprint;
        const auto reach = Half<Float4>() * max(abs(footprint), abs(zwxy(footprint)));
        const auto texel = One<Float4>() / convert<Float4>(image.getMipResolution(Zero<ASizeT>()));
        const auto step = max(reach, texel);
        const auto stepU = blend<false, true, true, true>(step, Zero<Float4>());
        const auto stepV = blend<true, false, true, true>(step, Zero<Float4>());

        const auto valueAt = [&](const Float4& offset)
        {
            return dot3v(image.sampleFiltered(intersection.texCoords + offset, footprint, wrap), weights);
        };
        const auto perU = (valueAt(stepU) - valueAt(-stepU)) / xxxx(step + step);
        const auto perV = (valueAt(stepV) - valueAt(-stepV)) / yyyy(step + step);
        const auto surface = object.differentialsAround(intersection);
        return zeroW(perU * surface.uGradient + perV * surface.vGradient);
    }
}
