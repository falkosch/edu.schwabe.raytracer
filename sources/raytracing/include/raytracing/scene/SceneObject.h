#pragma once

#include "../geometry/forms/Form.h"
#include "../shading/ObjectShader.h"

#include <memory>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  class SceneObject : public ObjectShader {
  public:
    explicit SceneObject(std::string id) noexcept;

    ~SceneObject() override;

    [[nodiscard]] const std::string &getId() const noexcept;

    [[nodiscard]] const Form *getForm() const noexcept;

    [[nodiscard]] Form *getForm() noexcept;

    void setForm(std::unique_ptr<const Form> value) noexcept;

    void setForm(const Form *borrowed) noexcept;

    // Takes the form's bounding anew, after the form changed (Mesh::deform); Scene::updateSceneGraph does it
    void updateBounding() noexcept override;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    // By the form's spans of the material's part, where its operands name materials (getOperandMaterials)
    [[nodiscard]] Float findMaterialCrossing(
        const RayCast &rayCast, const FacetIntersection *originIntersection, UInt_32 material,
        FacetIntersection &intersectionOut, bool &within
    ) const noexcept override;

    [[nodiscard]] SurfaceDifferentials differentialsAt(
        const RayCast &rayCast, const FacetIntersection *originIntersection, const FacetIntersection &hit
    ) const noexcept override;

    [[nodiscard]] bool hasImageMaps() const noexcept override;

    [[nodiscard]] bool filterNormal(FacetIntersection &hit) const noexcept override;

    [[nodiscard]] bool smoothPointAt(const FacetIntersection &hit, SmoothPoint &pointOut) const noexcept override;

    [[nodiscard]] bool isFinite() const noexcept override;

    [[nodiscard]] bool isFilled() const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return form ? form->getIndividualIntersectionCosts() : One<Float>();
    }

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept override;

    [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept override;

  protected:
    AxisAlignedBoundingBox bounding;
    // What a ray must meet to meet the form, in world space: the bounding with a margin for the rounding of the
    // rays' tests against it (bounded: a finite form's), or a plane's equation, the sum of a point's coordinates times
    // it is the point's height above the plane in the object's space (planar; a plane has no bounding), and how far a
    // form that isn't level reaches from it there (uneven; Form::planeReach)
    AxisAlignedBoundingBox rayBounding;
    Float4 halfSpace;
    Float planeReach{};
    bool bounded{};
    bool planar{};
    bool uneven{};
    std::unique_ptr<const Form> ownedForm;
    const Form *form;
    std::string id;

    // Whether the ray misses the object's bounding, or lies on one side of its plane: its form needs no test then
    [[nodiscard]] bool missesBounding(const RayCast &rayCast) const noexcept;
    [[nodiscard]] bool missesUnevenPlane(const RayCast &rayCast) const noexcept;

    // Whether the ray starts on the object's plane, which it doesn't meet again
    [[nodiscard]] bool leavesOwnPlane(const RayCast &rayCast, const FacetIntersection *ownOrigin) const noexcept;

    [[nodiscard]] Float transformIntersection(
        const RayCast &rayCast, const FacetIntersection &facetIntersection, FacetIntersection &intersectionOut
    ) const noexcept;
  };
}
