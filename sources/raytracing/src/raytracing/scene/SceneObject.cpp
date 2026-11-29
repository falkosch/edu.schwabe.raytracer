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

  RayCast transformRayCastToObjectSpace(
    const ASizeT objectOriginId, const RayCast& rayCast, const FacetIntersection* const originIntersection,
    const MFloat4x4& transposeInverseModelMatrix
  )
  {
    if (originIntersection && x(rayCast.originIds) == objectOriginId)
    {
      RayCast originatedRayCast = toObjectSpace(rayCast, transposeInverseModelMatrix, originIntersection->msVertex);

      // avoid self-occlusion when intersection is to be tested originated at the former intersection
      // when a direction has not significantly moved away from the surface
      const Float4 surfaceNormal = originIntersection->msSurfaceNormal;
      // dot3v: the negated normal's w is -0, which a 4-component dotv could turn into a -0 result for a perpendicular
      // ray; dot3v never returns -0
      const Float4 orientation = dot3v(
        originatedRayCast.ray.direction,
        blendMasked(-surfaceNormal, surfaceNormal, backfaceCulledv(originatedRayCast))
      );
      // we must move the originated ray if it faces towards the intersection
      if (isNegative(orientation))
      {
        // The more near the ray direction is parallel to the surface, the more add to the movement fraction.
        const Float4 far = farPoint(originatedRayCast);
        const Float4 movedOrigin =
          mix(far, originatedRayCast.ray.origin,
              multiplyAdd(SelfOcclusionEpsilon<Float4>(), orientation + Two<Float4>(), One<Float4>()));
        originatedRayCast.ray.origin = movedOrigin;
        // update of max distance required as we moved origin away from far point
        originatedRayCast.maxDistance = distance3(movedOrigin, far);
      }

      return originatedRayCast;
    }
    // Ray origin is not derived from intersection with this scene object,
    // so no other alternative is available as transforming it into object's space
    return toObjectSpace(rayCast, transposeInverseModelMatrix);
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
    const RayCast osr = transformRayCastToObjectSpace(
      reinterpret_cast<ASizeT>(this), r, originIntersection, transposeInverseModelMatrix
    );
    FacetIntersection osIntersectionOut = intersectionOut;

    if (outOfReach(osr, form->findNearestIntersection(osr, originIntersection, osIntersectionOut)))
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
    const RayCast osr = transformRayCastToObjectSpace(
      reinterpret_cast<ASizeT>(this), r, originIntersection, transposeInverseModelMatrix
    );
    FacetIntersection osIntersectionOut = intersectionOut;

    if (outOfReach(osr, form->findAnyIntersection(osr, originIntersection, osIntersectionOut)))
    {
      return r.maxDistance;
    }

    return transformIntersection(r, osIntersectionOut, intersectionOut);
  }
}
