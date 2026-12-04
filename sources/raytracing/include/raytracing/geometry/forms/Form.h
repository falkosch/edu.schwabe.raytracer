#pragma once

#include "../partitioning/GeometryNode.h"

#include <primitives.h>

namespace raytracer {
  using namespace primitives;

  class Form : public GeometryNode {
  public:
    ~Form() override;

    [[nodiscard]] virtual bool isInfinite() const noexcept;

    virtual AxisAlignedBoundingBox getBounding() const noexcept;

    [[nodiscard]] virtual ASizeT getFaceCount() const noexcept;

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept override;

    [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept override;
  };
}
