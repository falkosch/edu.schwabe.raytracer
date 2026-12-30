#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class Shader
    {
    public:
        virtual ~Shader() = default;

        [[nodiscard]] virtual OutputType
        sample(const ContainmentType& containment, const IntersectionType& intersection) const noexcept = 0;

        // Whether it samples an image, by the intersection's texture coordinates and footprint
        [[nodiscard]] virtual bool samplesImage() const noexcept
        {
            return false;
        }

        // Whether it takes the ray's width at the intersection (FacetIntersection::width)
        [[nodiscard]] virtual bool takesWidth() const noexcept
        {
            return false;
        }

        // Whether it shows points of light smaller than a pixel (stars): behind glass, the denoiser takes them for
        // noise, unless they are in its guides
        [[nodiscard]] virtual bool showsPoints() const noexcept
        {
            return false;
        }

        // The share of the light of a directional light's disc at the distance (LightInfo::showsDisc, discDistance)
        // that it lets through: a moon before the sun lets none
        [[nodiscard]] virtual Float passesDiscs(const IntersectionType&, Float) const noexcept
        {
            return One<Float>();
        }
    };
}
