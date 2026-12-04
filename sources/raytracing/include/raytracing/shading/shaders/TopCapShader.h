#pragma once

#include "../Shader.h"

namespace raytracer
{
    // A form around the y axis in two values: one on its top cap (a disc's top side, a box's, a capped cone's or a
    // truncated pyramid's top face, a loft mesh's top cap: where the intersection's model-space normal, msSurfaceNormal,
    // points along the cap's normal, +y unless the cap is tilted), the other elsewhere. A spot light's emitter glows
    // from its opening, the top cap.
    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class TopCapShader final : public Shader<ContainmentType, IntersectionType, OutputType>
    {
        OutputType onCap;
        OutputType elsewhere;
        Float4 capNormal;
        Float minCosine;

    public:
        // The least y of a unit normal on the top cap: the caps' normals are +y, the sides' of forms no wider than they
        // are high in model space lean less than 27 degrees from the horizontal
        static constexpr auto CapNormalY = static_cast<Float>(0.9);

        // The least cosine between a unit normal on a tilted cap and the cap's normal: the cap's flat facets have it
        static constexpr auto TiltedCapCosine = static_cast<Float>(0.999);

        TopCapShader(const OutputType& onCapIn, const OutputType& elsewhereIn) noexcept
            : onCap(onCapIn), elsewhere(elsewhereIn), capNormal(OneY<Float4>()), minCosine(CapNormalY)
        {
        }

        // A top cap of the unit model-space normal (a tilted one)
        TopCapShader(const OutputType& onCapIn, const OutputType& elsewhereIn, const Float4& capNormalIn) noexcept
            : onCap(onCapIn), elsewhere(elsewhereIn), capNormal(capNormalIn), minCosine(TiltedCapCosine)
        {
        }

        ~TopCapShader() override = default;

        [[nodiscard]] OutputType
        sample(const ContainmentType&, const IntersectionType& intersection) const noexcept override
        {
            return dot3(intersection.msSurfaceNormal, capNormal) > minCosine ? onCap : elsewhere;
        }
    };
}
