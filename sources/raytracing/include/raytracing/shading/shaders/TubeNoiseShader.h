#pragma once

#include "../../common/noise/OctaveNoise.h"
#include "GradientShader.h"

namespace raytracer
{
    using namespace vectorization;

    // A solid noise as a grey, wound around a tube by its texture coordinates: u once around it, v along it in units of
    // its girth, as a tree's trunk and branches have them (treeFacets). Its grooves follow each branch, where those of
    // a SolidNoiseShader keep to the object's axes. As many features go around every tube: a thinner one has finer ones
    class TubeNoiseShader final : public GradientShader
    {
    public:
        // sizes: of the largest features on a tube of the radius, in the same lengths, across it (x and z) and along it
        // (y), above 0
        TubeNoiseShader(const Float3& sizes, Float radius, const OctaveNoise& noise) noexcept;

        // Middle grey on average; two deviations of the noise reach 0 and 1, where it is cut off
        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        // The slope of the noise as bumps have it that are as high as given on a tube of the radius (in the scene's
        // lengths), and as much lower as another one is thinner
        [[nodiscard]] Float4
        gradient(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] bool takesWidth() const noexcept override;

    private:
        OctaveNoise noise;
        // the radius per size, and per the smallest one
        Float4 perSize;
        Float perSmallest;
        // 1 / the radius' girth
        Float perGirth;
    };
}
