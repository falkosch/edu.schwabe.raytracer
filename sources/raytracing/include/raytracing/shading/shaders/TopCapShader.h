#pragma once

#include "../Shader.h"

namespace raytracer
{
    // A form around the y axis in two values: one on its top cap (a disc's top side, a box's, a capped cone's or a
    // truncated pyramid's top face, a loft mesh's top cap: where the intersection's model-space normal, msSurfaceNormal,
    // points along +y), the other elsewhere. A spot light's emitter glows from its opening, the top cap.
    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class TopCapShader final : public Shader<ContainmentType, IntersectionType, OutputType>
    {
        OutputType onCap;
        OutputType elsewhere;

    public:
        // The least y of a unit normal on the top cap: the caps' normals are +y, the sides' of forms no wider than they
        // are high in model space lean less than 27 degrees from the horizontal
        static constexpr Float CapNormalY = 0.9f;

        TopCapShader(const OutputType& onCapIn, const OutputType& elsewhereIn) : onCap(onCapIn), elsewhere(elsewhereIn)
        {
        }

        ~TopCapShader() override = default;

        OutputType sample(const ContainmentType&, const IntersectionType& intersection) const override
        {
            return y(intersection.msSurfaceNormal) > CapNormalY ? onCap : elsewhere;
        }
    };
}
