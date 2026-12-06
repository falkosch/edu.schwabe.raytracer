#include "raytracing/geometry/transform_matrix.h"
#include "../../stdafx.h"

namespace raytracer
{
    MFloat4x4 transformMatrix(const TransformInfo& transform) noexcept
    {
        // transforms are applied in reverse order, like in OGL!
        return vectorization::scale(
            vectorization::rotate(
                vectorization::rotate(
                    vectorization::rotate(
                        vectorization::translate(Identity<MFloat4x4>(), transform.translation),
                        z(transform.rotation), OneZ<Float4>()
                    ),
                    y(transform.rotation), OneY<Float4>()
                ),
                x(transform.rotation), OneX<Float4>()
            ),
            transform.scale
        );
    }
}
