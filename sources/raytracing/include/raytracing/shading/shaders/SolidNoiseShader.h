#pragma once

#include "../../common/noise/OctaveNoise.h"
#include "GradientShader.h"

namespace raytracer
{
    using namespace vectorization;

    // A solid noise as a grey: in the object's space, so that it takes no texture coordinates, shows no seam and turns
    // with the object, but in lengths of the scene, so that an object scaled up has more of it, not larger. Its octaves
    // fade as they get as small as the ray (FacetIntersection::width)
    class SolidNoiseShader final : public GradientShader
    {
    public:
        // sizes: of the largest features along the object's axes, in lengths of the scene, above 0
        SolidNoiseShader(const Float3& sizes, const OctaveNoise& noise) noexcept;

        // Middle grey on average; two deviations of the noise reach 0 and 1, where it is cut off
        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        // The noise's own slope, also where the grey is cut off
        [[nodiscard]] Float4
        gradient(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        [[nodiscard]] bool takesWidth() const noexcept override;

    private:
        OctaveNoise noise;
        // 1 / the sizes, and per the smallest one
        Float4 perSize;
        Float perSmallest;
    };
}
