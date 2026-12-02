#pragma once

#include "../geometry/forms/Form.h"
#include "../shading/ObjectShader.h"

#include <memory>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  class SceneObject : public ObjectShader {
  public:
    explicit SceneObject(std::string id);

    ~SceneObject() override;

    const std::string &getId() const;

    // The index the pixels whose primary rays hit the object first get in the render's pass index map
    // (RaytraceOutput::passIndexMap), as an object index pass identifies objects; 0 (the default) is none, as where
    // rays leave the scene
    UInt_32 getPassIndex() const;

    void setPassIndex(UInt_32 value);

    const Form *getForm() const;

    Form *getForm();

    void setForm(std::unique_ptr<const Form> value);

    void setForm(const Form *borrowed);

    // Takes the form's bounding anew, after the form changed (Mesh::deform); Scene::updateSceneGraph does it
    void updateBounding() override;

    Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const override;

    Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const override;

    Float getIndividualIntersectionCosts() const override {
      return form ? form->getIndividualIntersectionCosts() : One<Float>();
    }

  protected:
    AxisAlignedBoundingBox bounding;
    std::unique_ptr<const Form> ownedForm;
    const Form *form;
    std::string id;
    UInt_32 passIndex{};

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const override;

    bool overlaps(const AxisAlignedBoundingBox &aabb) const override;

    Float transformIntersection(
        const RayCast &rayCast, const FacetIntersection &facetIntersection, FacetIntersection &intersectionOut
    ) const;
  };
}
