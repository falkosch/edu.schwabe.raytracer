#include <utility>

#include "../../stdafx.h"
#include "raytracing/scene/SceneObject.h"

#include "raytracing/geometry/forms/csg/merge_spans.h"

namespace raytracer
{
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

  UInt_32 SceneObject::getPassIndex() const noexcept
  {
    return passIndex;
  }

  void SceneObject::setPassIndex(const UInt_32 value) noexcept
  {
    passIndex = value;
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
    }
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

    // A ray that starts on the object starts at its object-space vertex there. The form leaves out where the ray starts
    // (the origin ids, a mesh by the origin's facet) instead of testing a moved origin, so that what it hits doesn't
    // depend on its reach. Other objects don't leave out anything, also if they share the form.
    RayCast transformRayCastToObjectSpace(
      const RayCast& rayCast, const FacetIntersection* const ownOrigin, const MFloat4x4& transposeInverseModelMatrix
    ) noexcept
    {
      if (ownOrigin)
      {
        return toObjectSpace(rayCast, transposeInverseModelMatrix, ownOrigin->msVertex);
      }
      RayCast objectSpaceRayCast = toObjectSpace(rayCast, transposeInverseModelMatrix);
      objectSpaceRayCast.originIds = Zero<Size2>();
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
    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    FacetIntersection osIntersectionOut = intersectionOut;
    osIntersectionOut.material = Zero<UInt_32>();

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
    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    FacetIntersection osIntersectionOut = intersectionOut;
    osIntersectionOut.material = Zero<UInt_32>();

    if (outOfReach(osr, form->findAnyIntersection(osr, ownOrigin, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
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
