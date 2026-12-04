#include "raytracing/geometry/forms/Form.h"
#include "../../../stdafx.h"

namespace raytracer {
  Form::~Form() = default;

  bool Form::isInfinite() const noexcept {
    return false;
  }

  ASizeT Form::getFaceCount() const noexcept {
    return Zero<ASizeT>();
  }

  AxisAlignedBoundingBox Form::getBounding() const noexcept {
    return AxisAlignedBoundingBox(oneW(NegativeOne<Float4>()), One<Float4>());
  }

  AxisAlignedBoundingBox Form::includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept {
    return extendBy(aabb, getBounding());
  }

  bool Form::overlaps(const AxisAlignedBoundingBox &aabb) const noexcept {
    return primitives::overlaps(aabb, getBounding());
  }
}
