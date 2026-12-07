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

    // The index the pixels whose primary rays hit the object first get in the render's pass index map
    // (RaytraceOutput::passIndexMap), as an object index pass identifies objects; 0 (the default) is none, as where
    // rays leave the scene
    [[nodiscard]] UInt_32 getPassIndex() const noexcept;

    void setPassIndex(UInt_32 value) noexcept;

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

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return form ? form->getIndividualIntersectionCosts() : One<Float>();
    }

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept override;

    [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept override;

  protected:
    AxisAlignedBoundingBox bounding;
    std::unique_ptr<const Form> ownedForm;
    const Form *form;
    std::string id;
    UInt_32 passIndex{};

    [[nodiscard]] Float transformIntersection(
        const RayCast &rayCast, const FacetIntersection &facetIntersection, FacetIntersection &intersectionOut
    ) const noexcept;
  };
}
