#include <utility>

#include "../../stdafx.h"
#include "raytracing/scene/SceneObject.h"

#include "raytracing/geometry/forms/csg/merge_spans.h"

namespace raytracer
{
  namespace
  {
    // The margins of the tests that rays take before the form's: a thousandth of the box's largest extent, of the
    // ray's reach and of its height above a plane, and the rounding of the coordinates. The form's test in the
    // object's space rounds differently from these, and without margins a few hits along the box's faces and edges
    // and at the end of the reach were lost (the Cornell box's preview differed in 99 pixels, Lighting's in 93; with
    // them the catalog's scenes are byte-identical).
    constexpr auto BoundingMargin = static_cast<Float>(1e-3);
    constexpr auto BoundingRounding = static_cast<Float>(64);
    constexpr auto ReachMargin = static_cast<Float>(1.001);
  }

  SceneObject::SceneObject(std::string idIn) noexcept
      : form(), id(std::move(idIn))
  {
    resetModelMatrix();
  }

  SceneObject::~SceneObject() = default;

  const std::string& SceneObject::getId() const noexcept
  {
    return id;
  }

  const Form* SceneObject::getForm() const noexcept
  {
    return form;
  }

  Form* SceneObject::getForm() noexcept
  {
    return const_cast<Form*>(form);
  }

  void SceneObject::setForm(std::unique_ptr<const Form> value) noexcept
  {
    this->ownedForm = std::move(value);
    this->form = this->ownedForm.get();
    updateBounding();
  }

  void SceneObject::setForm(const Form* borrowed) noexcept
  {
    this->ownedForm.reset();
    this->form = borrowed;
    updateBounding();
  }

  void SceneObject::updateBounding() noexcept
  {
    if (form)
    {
      bounding = transform(form->getBounding(), modelMatrix);
      const auto margin = Float4(
        BoundingMargin * max3(extents(bounding))
        + BoundingRounding * Epsilon<Float>() * max3(max(abs(bounding.minimum), abs(bounding.maximum)))
      );
      rayBounding = AxisAlignedBoundingBox(bounding.minimum - margin, bounding.maximum + margin);
      bounded = !form->isInfinite();
      // a point's height above the plane is that of the point in the object's space: linear in the point
      const auto plane = form->planeReach();
      planar = plane && !(plane->reach > Zero<Float>());
      uneven = plane && !planar;
      halfSpace = plane ? transposeInverseModelMatrix * plane->heights : Zero<Float4>();
      planeReach = plane ? plane->reach : Zero<Float>();
    }
  }

  // A ray that misses the object's box misses its form, and needn't be brought into the object's space to find that
  // out: a leaf of the scene's tree bounds two objects together, and the shadow cache's occluder is tried without the
  // tree, so that the rays of 34 to 71 % of the shadow rays' object tests in the check scenes miss the object's box.
  // A plane has no box and no place in the tree, so every ray that the tree's objects let pass tests it: one that
  // starts and ends on one side of it misses it (.backlog/DONE/rendering-performance.md has the measurements).
  bool SceneObject::missesBounding(const RayCast& rayCast) const noexcept
  {
    if (bounded)
    {
      return !overlapsWithin(rayCast, rayBounding, rayCast.maxDistance * ReachMargin);
    }
    if (!planar)
    {
      return uneven && missesUnevenPlane(rayCast);
    }
    // the heights of the ray's start and end above the plane (the same in every lane): both on one side, the start
    // off the plane by more than its rounding and the end by a share of the start's height. An end that is no number
    // (a reach without limit along the plane) compares false: no miss.
    const auto start = dotv(rayCast.ray.origin, halfSpace);
    const auto end = start + dot3v(rayCast.ray.direction, halfSpace) * Float4(rayCast.maxDistance * ReachMargin);
    const auto rounding =
      Float4(BoundingRounding * Epsilon<Float>()) * dotv(abs(rayCast.ray.origin), abs(halfSpace));
    const auto clearance = rounding + Float4(BoundingMargin) * abs(start);
    const auto above = (start > rounding) & (end > clearance);
    const auto below = (start < -rounding) & (end < -clearance);
    return !!x(above | below);
  }

  // The same for a plane whose form reaches from it: both ends farther off than that. On its own, as the reach in the
  // test above took 2 to 3 % of a render without any such plane
  bool SceneObject::missesUnevenPlane(const RayCast& rayCast) const noexcept
  {
    const auto start = dotv(rayCast.ray.origin, halfSpace);
    const auto end = start + dot3v(rayCast.ray.direction, halfSpace) * Float4(rayCast.maxDistance * ReachMargin);
    const auto reach =
      Float4(BoundingRounding * Epsilon<Float>()) * dotv(abs(rayCast.ray.origin), abs(halfSpace)) + Float4(planeReach);
    const auto clearance = reach + Float4(BoundingMargin) * abs(start);
    const auto above = (start > reach) & (end > clearance);
    const auto below = (start < -reach) & (end < -clearance);
    return !!x(above | below);
  }

  // Plane::findNearestIntersection's own answer for such a ray (SplittingPlane's nearestIntersection: a ray that
  // starts on the plane doesn't meet it again), before the ray is brought into the object's space
  bool SceneObject::leavesOwnPlane(const RayCast& rayCast, const FacetIntersection* const ownOrigin) const noexcept
  {
    return planar && ownOrigin && selfOcclusion(rayCast, reinterpret_cast<ASizeT>(form));
  }

  AxisAlignedBoundingBox SceneObject::includeInBounding(const AxisAlignedBoundingBox& aabb) const noexcept
  {
    return extendBy(aabb, bounding);
  }

  bool SceneObject::overlaps(const AxisAlignedBoundingBox& aabb) const noexcept
  {
    return primitives::overlaps(aabb, bounding);
  }

  Float SceneObject::transformIntersection(
    const RayCast& rayCast, const FacetIntersection& facetIntersection, FacetIntersection& intersectionOut
  ) const noexcept
  {
    // transform intersection point in msVertex to world-space
    const Float4 msVertex = facetIntersection.msVertex;
    const Float4 wsVertex = modelMatrix * msVertex;

    // the returned distance is in model-space, but we need it in world-space
    const Float4 wsDistance = distance3v(rayCast.ray.origin, wsVertex);
    if (allTrue(outOfReach(rayCast, wsDistance)))
    {
      return rayCast.maxDistance;
    }

    intersectionOut.msVertex = msVertex;

    const Float4 msSurfaceNormal = facetIntersection.msSurfaceNormal;
    intersectionOut.msSurfaceNormal = msSurfaceNormal;
    intersectionOut.vertex = wsVertex;
    intersectionOut.surfaceNormal = normalize3(transposeInverseModelMatrix * msSurfaceNormal);
    intersectionOut.smoothedNormal = normalize3(transposeInverseModelMatrix * facetIntersection.smoothedNormal);
    intersectionOut.texCoords = textureMatrix * facetIntersection.texCoords;
    intersectionOut.node = facetIntersection.node;
    intersectionOut.material = facetIntersection.material;
    intersectionOut.coverage = facetIntersection.coverage;
    // std::cout << "hit on " << intersectionOut.msVertex << std::endl;
    return x(wsDistance);
  }

  namespace
  {
    // The intersection the ray starts at if it lies on the object, otherwise null
    [[nodiscard]] const FacetIntersection* originOnObject(
      const SceneObject& object, const RayCast& rayCast, const FacetIntersection* const originIntersection
    ) noexcept
    {
      return x(rayCast.originIds) == reinterpret_cast<ASizeT>(&object) ? originIntersection : nullptr;
    }

    // What the ray sees of the object: one inside glass or water culls front faces, so that it finds where it leaves
    // them, but what is opaque and lies in there it sees from outside, as other rays do. A ray that knows the objects
    // it is inside of (RayCast::insideIds) sees everything else from outside, so it enters the glass within its glass
    [[nodiscard]] Float4::VectorBoolType cullingFor(const SceneObject& object, const RayCast& rayCast) noexcept
    {
      // (branches: few rays are inside anything)
      if (!frontfaceCulled(rayCast))
      {
        return rayCast.cullingMask;
      }
      const auto inside =
        rayCast.insideIds ? insideOf(rayCast, reinterpret_cast<ASizeT>(&object)) : object.mayTransmit();
      return inside ? rayCast.cullingMask : cullingOrientationToMask(NegativeOne<Int>());
    }

    // A ray that starts on the object starts at its object-space vertex there. The form leaves out where the ray starts
    // (the origin ids, a mesh by the origin's facet) instead of testing a moved origin, so that what it hits doesn't
    // depend on its reach. Other objects don't leave out anything, also if they share the form.
    RayCast transformRayCastToObjectSpace(
      const RayCast& rayCast, const FacetIntersection* const ownOrigin, const MFloat4x4& transposeInverseModelMatrix
    ) noexcept
    {
      // (a branch: few rays start on the object they are tested against)
      const auto origin = ownOrigin ? ownOrigin->msVertex : rayCast.ray.origin * transposeInverseModelMatrix;
      RayCast objectSpaceRayCast;
      ARCH_INLINE_CALLS objectSpaceRayCast = toObjectSpace(rayCast, transposeInverseModelMatrix, origin);
      if (!ownOrigin)
      {
        objectSpaceRayCast.originIds = Zero<Size2>();
      }
      return objectSpaceRayCast;
    }
  }

  // Finds the nearest intersection.
  // Note, the ray.direction is transformed from world-space to object-space.
  // Here it's important to preserve the "P + t*d" (more precisely the t)
  // relation, so we won't normalize the object-space direction.
  Float SceneObject::findNearestIntersection(
    const RayCast& r, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
  ) const noexcept
  {
    // (inlined, as the way into the object's space below: left out of line, they took 2 to 3 % of a render)
    ARCH_INLINE_CALLS if (missesBounding(r))
    {
      return r.maxDistance;
    }

    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    if (leavesOwnPlane(r, ownOrigin))
    {
      return r.maxDistance;
    }
    RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    osr.cullingMask = cullingFor(*this, r);
    FacetIntersection osIntersectionOut = intersectionOut;
    osIntersectionOut.material = Zero<UInt_32>();
    osIntersectionOut.coverage = One<Float>();

    if (outOfReach(osr, form->findNearestIntersection(osr, ownOrigin, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }

  Float SceneObject::findAnyIntersection(
    const RayCast& r, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
  ) const noexcept
  {
    ARCH_INLINE_CALLS if (missesBounding(r))
    {
      return r.maxDistance;
    }

    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    if (leavesOwnPlane(r, ownOrigin))
    {
      return r.maxDistance;
    }
    RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    osr.cullingMask = cullingFor(*this, r);
    FacetIntersection osIntersectionOut = intersectionOut;
    osIntersectionOut.material = Zero<UInt_32>();
    osIntersectionOut.coverage = One<Float>();

    if (outOfReach(osr, form->findAnyIntersection(osr, ownOrigin, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }

  SurfaceDifferentials SceneObject::differentialsAt(
    const RayCast& r, const FacetIntersection* const originIntersection, const FacetIntersection& hit
  ) const noexcept
  {
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const auto onForm =
      form->differentialsAt(transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix), hit)
          .placed(transposeInverseModelMatrix, hit.msSurfaceNormal);
    // the texture's transform (u', v') = textureMatrix (u, v, 0, 1), its first two rows
    const auto& uRow = textureMatrix.row0;
    const auto& vRow = textureMatrix.row1;
    return {
      multiplyAdd(yyyy(uRow), onForm.vGradient, xxxx(uRow) * onForm.uGradient),
      multiplyAdd(yyyy(vRow), onForm.vGradient, xxxx(vRow) * onForm.uGradient), onForm.curvature
    };
  }

  bool SceneObject::hasImageMaps() const noexcept
  {
    return form && form->hasImageMaps();
  }

  bool SceneObject::isFinite() const noexcept
  {
    return bounded;
  }

  bool SceneObject::isFilled() const noexcept
  {
    return form && (form->isSolid() || form->isInfinite());
  }

  bool SceneObject::filterNormal(FacetIntersection& hit) const noexcept
  {
    // the footprint (u1, v1, u2, v2) back from the texture's coordinates to the form's, where its maps lie: by the
    // inverse of the transform's first two rows and columns ((a, b), (c, d)), ((d, -b), (-c, a)) per the determinant
    const auto& uRow = textureMatrix.row0;
    const auto& vRow = textureMatrix.row1;
    const auto diagonal = blend<true, false, true, false>(xxxx(uRow), yyyy(vRow));
    const auto offDiagonal = blend<true, false, true, false>(xxxx(vRow), yyyy(uRow));
    const auto determinant = xxxx(uRow) * yyyy(vRow) - yyyy(uRow) * xxxx(vRow);
    const auto& footprint = hit.textureFootprint;
    const auto filtered =
      form->filteredNormal(hit, (footprint * diagonal - yxwz(footprint) * offDiagonal) / determinant);
    if (!(w(filtered) > Zero<Float>()))
    {
      return false;
    }
    hit.smoothedNormal = normalize3(transposeInverseModelMatrix * zeroW(filtered));
    return true;
  }

  bool SceneObject::smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept
  {
    if (!form->smoothPointAt(hit, pointOut))
    {
      return false;
    }
    pointOut.vertex = modelMatrix * pointOut.msVertex;
    pointOut.normal = normalize3(transposeInverseModelMatrix * pointOut.normal);
    return true;
  }

  Float SceneObject::findMaterialCrossing(
    const RayCast& r, const FacetIntersection* const originIntersection, const UInt_32 ofMaterial,
    FacetIntersection& intersectionOut, bool& within
  ) const noexcept
  {
    within = false;
    if (ofMaterial == AnyMaterial || operandMaterials.empty() || !form->isSolid())
    {
      return findNearestIntersection(r, originIntersection, intersectionOut);
    }
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    SpanList part;
    form->findMaterialSpans(osr, ofMaterial, Zero<UInt_32>(), part);

    // the first bound ahead: an entry may lie at the start, an exit there is behind
    const SpanBound* crossing = nullptr;
    for (const auto& span : part)
    {
      if (span.entry.distance >= part.knownUntil)
      {
        break;
      }
      if (span.entry.distance >= Zero<Float>())
      {
        crossing = &span.entry;
        break;
      }
      if (span.exit.distance >= part.knownUntil)
      {
        break;
      }
      if (span.exit.distance > Zero<Float>())
      {
        crossing = &span.exit;
        break;
      }
    }
    if (!crossing || outOfReach(osr, crossing->distance) || !(crossing->distance < Infinity<Float>()))
    {
      return r.maxDistance;
    }

    // inside the object where its solid goes on to both sides of the crossing
    SpanList solid;
    form->findSpans(osr, solid);
    const auto margin = sameCrossing(crossing->distance);
    for (const auto& span : solid)
    {
      if (span.entry.distance < crossing->distance - margin && span.exit.distance > crossing->distance + margin)
      {
        within = true;
        break;
      }
    }

    FacetIntersection osIntersectionOut = intersectionOut;
    osIntersectionOut.material = Zero<UInt_32>();
    osIntersectionOut.coverage = One<Float>();
    form->spanIntersection(osr, *crossing, osIntersectionOut);
    if (crossing->flipped)
    {
      osIntersectionOut.msSurfaceNormal = -osIntersectionOut.msSurfaceNormal;
      osIntersectionOut.surfaceNormal = -osIntersectionOut.surfaceNormal;
      osIntersectionOut.smoothedNormal = -osIntersectionOut.smoothedNormal;
    }
    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }
}
