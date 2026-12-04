#pragma once

#include <primitives.h>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct KDTreePlane {
    // axial-distance from min to point on split-axis; range (0.0, 1.0)
    Float t;

    // split-axis
    ASizeT splitAxis;

    KDTreePlane() noexcept;

    KDTreePlane(const Float t, const ASizeT splitAxis) noexcept;

    [[nodiscard]] const Float4 splitMax(const Float4 &min, const Float4 &max) const noexcept;

    [[nodiscard]] const Float4 splitMin(const Float4 &min, const Float4 &max) const noexcept;

    [[nodiscard]] const Float4 splitMax(const AxisAlignedBoundingBox &aabb) const noexcept;

    [[nodiscard]] const Float4 splitMin(const AxisAlignedBoundingBox &aabb) const noexcept;
  };
}
