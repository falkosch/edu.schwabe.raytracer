#pragma once

#include "../../geometry/FacetIntersection.h"
#include "../Shader.h"

namespace raytracer
{
    using namespace vectorization;

    class ObjectShader;

    // A normal channel (ObjectShader::Material::normal): its samples are unit normals in the scene (w 0). What a ray is
    // too wide to see of its bumps can count as roughness instead
    class NormalShader : public Shader<ObjectShader, FacetIntersection, Float4>
    {
    public:
        // The mean square of the slopes, of both directions together, that the intersection's width hides (0: none, or
        // not known): GGX's and Beckmann's roughness squared
        [[nodiscard]] virtual Float
        hiddenSlopes(const ObjectShader& object, const FacetIntersection& intersection) const noexcept;
    };
}
