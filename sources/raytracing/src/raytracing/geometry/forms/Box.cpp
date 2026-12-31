#include "raytracing/geometry/forms/Box.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/spherical_differentials.h"
#include "raytracing/geometry/forms/convex_span.h"

namespace raytracer {
  Box::Box() noexcept : Box(BoxTextureMapping::PerFace) {
  }

  Box::Box(const BoxTextureMapping textureMappingIn) noexcept
      : bounding(oneW(NegativeOne<Float4>()), One<Float4>()), textureMapping(textureMappingIn) {
  }

  Box::Box(const AxisAlignedBoundingBox &boundingIn) noexcept
      : bounding(boundingIn), textureMapping(BoxTextureMapping::PerFace) {
  }

  Box::Box(const Float4 &min, const Float4 &max) noexcept
      : bounding(min, max), textureMapping(BoxTextureMapping::PerFace) {
  }

  Box::~Box() = default;

  AxisAlignedBoundingBox Box::getBounding() const noexcept {
    return bounding;
  }

  namespace {
    // The face's own coordinates in [0, 1], upright as seen from outside (BoxTextureMapping::PerFace)
    Float4
    faceCoordinates(const Float4 &msVertex, const Float4 &normal, const AxisAlignedBoundingBox &bounding) noexcept {
      using Mask = Float4::VectorBoolType;
      const auto relative = clamp(
          (msVertex - bounding.minimum) / max(extents(bounding), Epsilon<Float4>()), Zero<Float4>(), One<Float4>()
      );
      // The coordinates that run the other way: z on the faces at +x (seen from +x, right is -z) and +y (the top
      // face with -z up, the bottom face with +z up), x on the face at -z (seen from -z, right is -x)
      const auto positive = normal > Zero<Float4>();
      const auto flipZ = xxxx(positive | yxwz(positive));
      const auto flipX = zzzz(normal < Zero<Float4>());
      const auto flip = blend<false, true, false, true>(blend<false, false, true, false>(flipX, flipZ), Zero<Mask>());
      const auto mapped = select(flip, One<Float4>() - relative, relative);
      // (u, v) is (z, y) on the faces across x, (x, z) on those across y and (x, y) on those across z
      const auto across = normal != Zero<Float4>();
      const auto uv = select(
          xxxx(across), swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::Z, VectorIndices::Y>(mapped),
          select(
              yyyy(across), swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(mapped),
              mapped
          )
      );
      return blend<false, false, true, true>(uv, OneW<Float4>());
    }

    void surfaceAt(const Float d, const RayCast &rayCast, const Box &b, FacetIntersection &intersectionOut) noexcept {
      const Float4 msVertex = point(rayCast.ray, d);
      const Float4 orientation = msVertex - center(b.bounding);
      // relative to the half lengths, the largest component tells the face also for boxes that aren't cubes
      const Float4 normal = axisAlignedNormal3(orientation / max(halfLengths(b.bounding), Epsilon<Float4>()));
      intersectionOut.msVertex = msVertex;
      intersectionOut.msSurfaceNormal = normal;
      intersectionOut.vertex = msVertex;
      intersectionOut.surfaceNormal = normal;
      intersectionOut.smoothedNormal = normal;
      intersectionOut.texCoords = b.textureMapping == BoxTextureMapping::Spherical
                                      ? mapSpherical(normalize(orientation))
                                      : faceCoordinates(msVertex, normal, b.bounding);
      intersectionOut.node = &b;
    }

    [[nodiscard]] Float computeFacetIntersection(
        const Float d, const RayCast &rayCast, const Box &b, FacetIntersection &intersectionOut
    ) noexcept {
      if (outOfReach(rayCast, d)) {
        return rayCast.maxDistance;
      }
      surfaceAt(d, rayCast, b, intersectionOut);
      return d;
    }
  }

  Float Box::findNearestIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    ARCH_INLINE_CALLS return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  Float Box::findAnyIntersection(
      const RayCast &rayCast, const FacetIntersection *const, FacetIntersection &intersectionOut
  ) const noexcept {
    ARCH_INLINE_CALLS return computeFacetIntersection(
        nearestIntersection(rayCast, bounding, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
    );
  }

  bool Box::isSolid() const noexcept {
    return true;
  }

  void Box::findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept {
    addConvexSpan(
        rayCast, crossings(rayCast.ray, bounding), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
        spansOut
    );
  }

  void Box::spanIntersection(
      const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
  ) const noexcept {
    surfaceAt(bound.distance, rayCast, *this, intersectionOut);
  }

  SurfaceDifferentials Box::differentialsAt(const RayCast &, const FacetIntersection &hit) const noexcept {
    // the faces' own coordinates are those of the forms in a box (box_face_coordinates.h)
    return textureMapping == BoxTextureMapping::Spherical
               ? sphericalDifferentials(hit.msVertex - center(bounding))
               : boxFaceDifferentials(bounding, boxFaceOf(hit.msSurfaceNormal));
  }
}
