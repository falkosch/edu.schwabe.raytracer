#pragma once

#include "../SmoothPoint.h"
#include "../SurfaceDifferentials.h"
#include "../partitioning/GeometryNode.h"
#include "SpanList.h"

#include <primitives.h>

#include <optional>

namespace raytracer {
  using namespace primitives;

  class Form : public GeometryNode {
  public:
    ~Form() override;

    [[nodiscard]] virtual bool isInfinite() const noexcept;

    // The plane that a form without bounds lies along, a point's height over it by the dot product with it (the point's
    // w 1), and how far its surface reaches from it to either side: a ray that stays farther away on one side misses it
    struct PlaneReach {
      Float4 heights;
      Float reach;
    };

    // Of such a form that has one; none for any other: a ray has to test it
    [[nodiscard]] virtual std::optional<PlaneReach> planeReach() const noexcept;

    virtual AxisAlignedBoundingBox getBounding() const noexcept;

    [[nodiscard]] virtual ASizeT getFaceCount() const noexcept;

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept override;

    [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept override;

    // Whether it bounds a solid, whose spans findSpans gives: the operands of a CSG node must (a disc doesn't)
    [[nodiscard]] virtual bool isSolid() const noexcept;

    // How many of SpanBound::operands' bits its spans take for the operands of the CSG forms in it: none where it isn't
    // one
    [[nodiscard]] virtual ASizeT getOperandBits() const noexcept;

    // The spans of the ray's line inside the solid, in their order along it (for a CSG node): those that end ahead of
    // the ray's start and begin within its reach. Culling doesn't apply. A ray that starts on the form itself (its
    // origin ids) starts outside where it leaves the solid there, else inside it (the span's entry behind it). The
    // ray's direction may have any length. None where the form isn't a solid.
    virtual void findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept;

    // The spans of the part of the solid that is of the material (FacetIntersection::material), as findSpans gives
    // the solid's: all of it or none for a form without operands, by `own`, the material of what names none in it
    // (its operand's, or the object's own, 0). A CSG form's part is what its operands of that material build: what
    // the others add is left out, what any of them takes away is taken away (a subtracted operand's material is its
    // cut's surface only, no part).
    virtual void findMaterialSpans(
        const RayCast &rayCast, UInt_32 material, UInt_32 own, SpanList &spansOut
    ) const noexcept;

    // The cycles of findSpans, as getIndividualIntersectionCosts tells the nearest test's: what a CSG node or layer
    // counts for an operand. The nearest test's, where a form's spans don't take longer.
    [[nodiscard]] virtual Float getSpanCosts() const noexcept;

    // The intersection at a bound of those spans, of the same ray cast: the surface there, its normal outwards
    virtual void spanIntersection(
        const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
    ) const noexcept;

    // How its texture coordinates and its normal vary around a hit of the ray cast on it, in the form's space: of the
    // hit's record its msVertex, msSurfaceNormal and node. For the hits that filter a texture or trace a ray's
    // footprint on, once per hit, not part of the tests. Flat and one texel all over unless an override knows better.
    [[nodiscard]] virtual SurfaceDifferentials
    differentialsAt(const RayCast &rayCast, const FacetIntersection &hit) const noexcept;

    // Whether it has images of its own that the hits of a ray with an extent (RayCone) are filtered by: the cutouts
    // and normal maps of a mesh
    [[nodiscard]] virtual bool hasImageMaps() const noexcept;

    // The smooth normal of a hit on it (its msVertex, msSurfaceNormal, node and material), in the form's space, bent
    // by the mean of its normal map over a ray's footprint in the form's own texture coordinates (as RayCone::footprint
    // gives it), w 1. 0 where the hit's normal is as good: no map, or a footprint of few texels
    // (NormalMap::sampleFiltered)
    [[nodiscard]] virtual Float4
    filteredNormal(const FacetIntersection &hit, const Float4 &footprint) const noexcept;

    // The point of the curved surface that its smoothed normals tell of over a hit on it (its msVertex, msSurfaceNormal
    // and node), in the form's space (the point's vertex stays unset). Whether there is one off the hit: a flat facet
    // that faces away from a light lies in its own shadow, where the surface it stands for is still lit, so that dark
    // facets show where a light grazes a coarse mesh (Hanika 2021). Not where the surface is hollow, which would put it
    // below the facet. No form but those of facets has one
    [[nodiscard]] virtual bool smoothPointAt(const FacetIntersection &hit, SmoothPoint &pointOut) const noexcept;

    // The same at a bound of its spans, with the unit normal there as spanIntersection gives it
    [[nodiscard]] virtual SurfaceDifferentials
    spanDifferentials(const RayCast &rayCast, const SpanBound &bound, Float4 &normalOut) const noexcept;
  };
}
