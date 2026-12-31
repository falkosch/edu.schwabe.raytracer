#pragma once

#include "../ObjectShader.h"

namespace raytracer
{
    using namespace vectorization;

    // A channel that knows by itself how its values change over the surface, in one go: a noise its derivative, an
    // image the differences of its texels. What takes the slope of a channel (BumpShader) asks it, and samples the
    // others around the hit
    class GradientShader : public Shader<ObjectShader, FacetIntersection, Float4>
    {
    public:
        // How much the sample's x grows per length along each axis of the scene at the intersection (w 0)
        [[nodiscard]] virtual Float4
        gradient(const ObjectShader& object, const FacetIntersection& intersection) const noexcept = 0;

        // The mean square of the gradient's part that the intersection's width hides (NormalShader::hiddenSlopes): 0
        // for a channel that doesn't know it
        [[nodiscard]] virtual Float
        hiddenSlopes(const ObjectShader& object, const FacetIntersection& intersection) const noexcept;
    };
}
