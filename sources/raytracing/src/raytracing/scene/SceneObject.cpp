#include <utility>

#include "../../stdafx.h"
#include "raytracing/scene/SceneObject.h"

namespace raytracer
{
  SceneObject::SceneObject(std::string idIn) : ObjectShader(), bounding(), ownedForm(), form(), id(std::move(idIn))
  {
    resetModelMatrix();
  }

  SceneObject::~SceneObject() = default;

  const std::string& SceneObject::getId() const
  {
    return id;
  }

  UInt_32 SceneObject::getPassIndex() const
  {
    return passIndex;
  }

  void SceneObject::setPassIndex(const UInt_32 value)
  {
    passIndex = value;
  }

  const Form* SceneObject::getForm() const
  {
    return form;
  }

  Form* SceneObject::getForm()
  {
    return const_cast<Form*>(form);
  }

  void SceneObject::setForm(std::unique_ptr<const Form> value)
  {
    this->ownedForm = std::move(value);
    this->form = this->ownedForm.get();
    updateBounding();
  }

  void SceneObject::setForm(const Form* borrowed)
  {
    this->ownedForm.reset();
    this->form = borrowed;
    updateBounding();
  }

  void SceneObject::updateBounding()
  {
    if (form)
    {
      bounding = transform(form->getBounding(), modelMatrix);
    }
  }

  AxisAlignedBoundingBox SceneObject::includeInBounding(const AxisAlignedBoundingBox& aabb) const
  {
    return extendBy(aabb, bounding);
  }

  bool SceneObject::overlaps(const AxisAlignedBoundingBox& aabb) const
  {
    return primitives::overlaps(aabb, bounding);
  }

  Float SceneObject::transformIntersection(
    const RayCast& rayCast, const FacetIntersection& facetIntersection, FacetIntersection& intersectionOut
  ) const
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
    // std::cout << "hit on " << intersectionOut.msVertex << std::endl;
    return x(wsDistance);
  }

  namespace
  {
    // The intersection the ray starts at if it lies on the object, otherwise null
    const FacetIntersection* originOnObject(
      const SceneObject& object, const RayCast& rayCast, const FacetIntersection* const originIntersection
    )
    {
      return x(rayCast.originIds) == reinterpret_cast<ASizeT>(&object) ? originIntersection : nullptr;
    }

    // A ray that starts on the object starts at its object-space vertex there. The form leaves out where the ray starts
    // (the origin ids, a mesh by the origin's facet) instead of testing a moved origin, so that what it hits doesn't
    // depend on its reach. Other objects don't leave out anything, also if they share the form.
    RayCast transformRayCastToObjectSpace(
      const RayCast& rayCast, const FacetIntersection* const ownOrigin, const MFloat4x4& transposeInverseModelMatrix
    )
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
  ) const
  {
    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    FacetIntersection osIntersectionOut = intersectionOut;

    if (outOfReach(osr, form->findNearestIntersection(osr, ownOrigin, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }

  Float SceneObject::findAnyIntersection(
    const RayCast& r, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
  ) const
  {
    // check for intersections with the Form
    const auto* const ownOrigin = originOnObject(*this, r, originIntersection);
    const RayCast osr = transformRayCastToObjectSpace(r, ownOrigin, transposeInverseModelMatrix);
    FacetIntersection osIntersectionOut = intersectionOut;

    if (outOfReach(osr, form->findAnyIntersection(osr, ownOrigin, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }
}
