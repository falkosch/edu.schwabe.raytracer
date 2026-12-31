#pragma once

#include "Intersectable.h"
#include "SmoothPoint.h"
#include "SurfaceDifferentials.h"
#include "TransformInfo.h"
#include "partitioning/GeometryNode.h"

namespace raytracer
{
  using namespace vectorization;

  class ObjectGeometry : public GeometryNode
  {
  public:
    ObjectGeometry() noexcept;

    ~ObjectGeometry() override;

    void resetModelMatrix() noexcept;

    void rotate(const Float3& rotation) noexcept;

    void translate(const Float3& translation) noexcept;

    void scale(const Float3& scale) noexcept;

    // Its place: the scale, then the rotations, then the translation (transformMatrix)
    [[nodiscard]] const TransformInfo& getTransform() const noexcept;

    // The index the pixels whose primary rays hit the object first get in the render's pass index map
    // (RaytraceOutput::passIndexMap), as an object index pass identifies objects; 0 (the default) is none, as where
    // rays leave the scene. Kept here, not with the scene's objects: the hit names its object as this
    // (SceneIntersection::object), and a checked cast per pixel is what the render doesn't pay for
    [[nodiscard]] UInt_32 getPassIndex() const noexcept;

    void setPassIndex(UInt_32 value) noexcept;

    // In place of a material: the whole object
    static constexpr UInt_32 AnyMaterial = ~UInt_32{};

    // The nearest crossing of the ray with the bounds of the part of the object that is of the material
    // (FacetIntersection::material, Form::findMaterialSpans; AnyMaterial: of the object), as findNearestIntersection
    // gives the object's: where a scattering medium ends. within: whether the crossing lies inside the object (the
    // part of another material goes on behind it) and not on its surface. The whole object's, on its surface, unless
    // an override knows of parts.
    [[nodiscard]] virtual Float findMaterialCrossing(
        const RayCast& rayCast, const FacetIntersection* originIntersection, UInt_32 material,
        FacetIntersection& intersectionOut, bool& within
    ) const noexcept;

    // How the object's surface goes on around a hit of the ray, in the scene's space and with its texture's transform
    // (Form::differentialsAt): for the hits that filter a texture or trace a ray's footprint on.
    // originIntersection: as findNearestIntersection had it. One texel all over and flat unless an override knows more
    [[nodiscard]] virtual SurfaceDifferentials differentialsAt(
        const RayCast& rayCast, const FacetIntersection* originIntersection, const FacetIntersection& hit
    ) const noexcept;

    // The same around a hit whose ray isn't at hand: by one straight onto the surface there (the forms put together
    // from others look for what it meets)
    [[nodiscard]] SurfaceDifferentials differentialsAround(const FacetIntersection& hit) const noexcept;

    // The gradient of a value over the object's space as one over the scene's, per length there (w 0)
    [[nodiscard]] Float4 toSceneGradient(const Float4& gradient) const noexcept;

    // An offset in the scene (w 0) as one in the object's space
    [[nodiscard]] Float4 toObjectSpace(const Float4& offset) const noexcept;

    // Whether its form has images of its own (Form::hasImageMaps); false unless an override knows better
    [[nodiscard]] virtual bool hasImageMaps() const noexcept;

    // Bends the hit's smoothed normal by the mean of its normal map over the hit's texture footprint, in place of the
    // map's normal at its point (Form::filteredNormal). Whether it did: not where the hit's normal is as good
    [[nodiscard]] virtual bool filterNormal(FacetIntersection& hit) const noexcept;

    // The point of the curved surface that the form's smoothed normals tell of over a hit on it, in both spaces
    // (Form::smoothPointAt). Whether there is one off the hit: false unless an override knows better
    [[nodiscard]] virtual bool smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept;

    // Whether the object has bounds (a plane has none)
    [[nodiscard]] virtual bool isFinite() const noexcept;

    // Whether something of it is behind its surface: a solid's inside, or what lies under an infinite plane (a lake's
    // water); not a disc or an open mesh
    [[nodiscard]] virtual bool isFilled() const noexcept;

  protected:
    MFloat4x4 modelMatrix, transposeInverseModelMatrix;

    TransformInfo transformInfo;

    UInt_32 passIndex{};

    void updateModelMatrix() noexcept;

    virtual void updateBounding() noexcept = 0;
  };
}
