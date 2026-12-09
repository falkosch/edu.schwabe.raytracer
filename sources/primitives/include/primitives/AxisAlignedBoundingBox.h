#pragma once

#include "RayCast.h"

namespace primitives
{
  using namespace vectorization;

  struct [[nodiscard]] AxisAlignedBoundingBox
  {
    Float4 minimum, maximum;

    AxisAlignedBoundingBox() noexcept;
    explicit AxisAlignedBoundingBox(const Float4& a, const Float4& b) noexcept;
  };

  Float4 extents(const AxisAlignedBoundingBox& box) noexcept;

  Float4 halfLengths(const AxisAlignedBoundingBox& box) noexcept;

  Float4 center(const AxisAlignedBoundingBox& box) noexcept;
  Float4 center(const AxisAlignedBoundingBox& box, const Float4& halfLengths) noexcept;

  [[nodiscard]] Float surfaceArea(const AxisAlignedBoundingBox& box) noexcept;
  /**
   * @param box the box
   * @param extents \c extents(box)
   * @return surface area for the rectangular cuboid of \p box, i.e. \c A=2(z*y+z*x+y*x)
   */
  [[nodiscard]] Float surfaceArea(const AxisAlignedBoundingBox& box, const Float4& extents) noexcept;

  AxisAlignedBoundingBox extendBy(const AxisAlignedBoundingBox& box, const Float4& by) noexcept;
  AxisAlignedBoundingBox extendBy(const AxisAlignedBoundingBox& box, const Float4& byMin, const Float4& byMax) noexcept;
  AxisAlignedBoundingBox extendBy(const AxisAlignedBoundingBox& box, const AxisAlignedBoundingBox& by) noexcept;

  AxisAlignedBoundingBox clamp(const AxisAlignedBoundingBox& box, const AxisAlignedBoundingBox& by) noexcept;

  /**
   * Based on: Transforming Axis-Aligned Bounding Boxes by Jim Arvo (Graphics Gems, Academic Press, 1990)
   * https://github.com/erich666/GraphicsGems/blob/master/gems/TransBox.c
   */
  AxisAlignedBoundingBox transform(const AxisAlignedBoundingBox& box, const MFloat4x4& by) noexcept;

  [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox& box, const Float4& by) noexcept;
  /**
   * Tests whether two boxes overlap but does not compute intersection coefficients.
   * @return \c true if \p a and \p b intersect, otherwise \c false
   */
  [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b) noexcept;
  [[nodiscard]] bool overlaps(const RayCast& rayCast, const AxisAlignedBoundingBox& box) noexcept;
  // Like overlaps(rayCast, box), but with the given reach in place of the ray's (a longer one: for a test that must
  // not miss what the ray reaches by its rounding); a ray whose distances are no numbers overlaps
  [[nodiscard]] bool overlapsWithin(const RayCast& rayCast, const AxisAlignedBoundingBox& box, Float reach) noexcept;
  Float4::VectorBoolType
  overlaps(const RayCast& rayCast, const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b) noexcept;
  // Like overlaps(rayCast, a, b), and sets entryDistancesOut to the distances where the ray enters the boxes' slabs:
  // x and y for a, z and w for b (negative if the ray starts inside).
  Float4::VectorBoolType overlaps(
      const RayCast& rayCast, const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b,
      Float4& entryDistancesOut
  ) noexcept;

  [[nodiscard]] Float
  nearestIntersection(const RayCast& rayCast, const AxisAlignedBoundingBox& box, Size2::ValueType originId) noexcept;

  // The distances along the ray's line (its direction of any length) where it enters (x) and leaves (y) the box, the
  // span a CSG operand has; z and w 0. x > y where it misses.
  Float4 crossings(const Ray& ray, const AxisAlignedBoundingBox& box) noexcept;

  // The signed distance of a point (its w ignored) from the box's surface, negative inside: exact, along the faces'
  // normals inside and beside them, from the edges and corners beyond those
  // (https://iquilezles.org/articles/distfunctions/, box)
  [[nodiscard]] Float signedDistance(const AxisAlignedBoundingBox& box, const Float4& point) noexcept;
}
