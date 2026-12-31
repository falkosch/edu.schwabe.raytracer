#include "raytracing/shading/shaders/TubeNoiseShader.h"
#include "../../../stdafx.h"

#include <numbers>

namespace raytracer
{
    namespace
    {
        // A tube's girth in radii, two pi
        constexpr auto Girth = static_cast<Float>(2 * std::numbers::pi);

        // The way around the tube at the hit: its cosine and sine (x and z), and how far along it (y), in radii
        [[nodiscard]] Float4 aroundTube(const FacetIntersection& intersection) noexcept
        {
            Float4 sine;
            Float4 cosine;
            const auto angles = zeroW(intersection.texCoords) * Float4(Girth);
            sincos(xxxx(angles), sine, cosine);
            return zeroW(blend<false, false, true, false>(
                blend<true, false, false, false>(yyyy(angles), cosine), sine
            ));
        }

        // How many radii the ray's width covers, across the tube or along it
        [[nodiscard]] Float widthInRadii(
            const SurfaceDifferentials& surface, const FacetIntersection& intersection
        ) noexcept
        {
            return intersection.width * Girth * max(length3(surface.uGradient), length3(surface.vGradient));
        }
    }

    TubeNoiseShader::TubeNoiseShader(const Float3& sizes, const Float radius, const OctaveNoise& noiseIn) noexcept
        : noise(noiseIn), perSize(zeroW(Float4(radius) / convert<Float4>(sizes, One<Float>()))),
          perSmallest(max3(perSize)), perGirth(One<Float>() / (Girth * radius))
    {
    }

    Float4 TubeNoiseShader::sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept
    {
        const auto width = widthInRadii(object.differentialsAround(intersection), intersection) * perSmallest;
        const auto value = noise.at(aroundTube(intersection) * perSize, width);
        return oneW(clamp(wwww(value) + Half<Float4>(), Zero<Float4>(), One<Float4>()));
    }

    Float4 TubeNoiseShader::gradient(const ObjectShader& object, const FacetIntersection& intersection) const noexcept
    {
        const auto surface = object.differentialsAround(intersection);
        // (v grows by one over the tube's own girth)
        const auto perOwnGirth = length3(surface.vGradient);
        const auto width = widthInRadii(surface, intersection) * perSmallest;
        // a branch: at most hits of diffuse rays, whose cones are wide, no noise is left
        if (!(width < OctaveNoise::VanishingWidth) || !(perOwnGirth > Zero<Float>()))
        {
            return Zero<Float4>();
        }
        const auto place = aroundTube(intersection);
        // per radian around the tube (the cosine falls by the sine, the sine grows by the cosine) and per radius along
        const auto slope = noise.at(place * perSize, width) * perSize;
        const auto around = zzzz(slope) * xxxx(place) - xxxx(slope) * zzzz(place);
        const auto rise = around * surface.uGradient + yyyy(slope) * surface.vGradient;
        return zeroW(rise * Float4(Girth * perGirth / perOwnGirth));
    }

    bool TubeNoiseShader::takesWidth() const noexcept
    {
        return true;
    }
}
