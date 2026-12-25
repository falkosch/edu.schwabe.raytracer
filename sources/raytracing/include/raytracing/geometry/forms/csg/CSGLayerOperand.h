#pragma once

#include "../../TransformInfo.h"
#include "../Form.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // An operand of a CSG layer, a positive solid or a cutout: a solid form of its own (or one it borrows from the
    // resources, a mesh), placed in the layer's space. It
    // keeps what its placement needs: nothing where the transform leaves the form as it is, the translation and the
    // scale (4 values) where it moves the form and scales it the same along each axis, the model matrix and its
    // transposed inverse where it turns, stretches or mirrors it. A node of the layer's KD-tree.
    class CSGLayerOperand : public GeometryNode
    {
    public:
        // The cycles beyond its form's spans (Form::getSpanCosts), about: its box's test, the span list it fills and the
        // events the layer sorts in (csg_benchmarks.cpp times the layer as a whole)
        static constexpr auto SweepCosts = static_cast<Float>(20);

        CSGLayerOperand(std::unique_ptr<const Form> form, const TransformInfo& transform, bool cutout);

        // One that borrows its form, which outlives the layer (a mesh the resources hold)
        CSGLayerOperand(const Form* borrowed, const TransformInfo& transform, bool cutout);

        CSGLayerOperand(CSGLayerOperand&& other) noexcept;

        CSGLayerOperand& operator=(CSGLayerOperand&& other) noexcept;

        ~CSGLayerOperand() override;

        [[nodiscard]] const Form& getForm() const noexcept;

        // Whether it borrows its form, which may then be other operands' too
        [[nodiscard]] bool isBorrowed() const noexcept;

        // Whether the layer takes it away from its positive solids
        [[nodiscard]] bool isCutout() const noexcept;

        // Whether its transform moves the form at all
        [[nodiscard]] bool isPlaced() const noexcept;

        // Whether it needs the matrices: its transform turns, stretches or mirrors the form
        [[nodiscard]] bool hasMatrices() const noexcept;

        // The form's bounds in the layer's space
        [[nodiscard]] const AxisAlignedBoundingBox& getBounding() const noexcept;

        // The matrix that places the form in the layer's space
        [[nodiscard]] MFloat4x4 getModelMatrix() const noexcept;

        // The ray in the form's space: the same distances along it, its direction scaled with the space
        [[nodiscard]] RayCast toFormSpace(const RayCast& rayCast) const noexcept;

        // A normal of the form in the layer's space
        [[nodiscard]] Float4 toLayerSpace(const Float4& normal) const noexcept;

        // How the form's surface goes on around a point (Form::differentialsAt) with its unit normal there, both the
        // form's, in the layer's space
        [[nodiscard]] SurfaceDifferentials
        toLayerSpace(const SurfaceDifferentials& differentials, const Float4& normal) const noexcept;

        // The form's intersection, brought into the layer's space where it is placed
        void toLayerSpace(const RayCast& rayCast, Float distance, FacetIntersection& intersection) const noexcept;

        // The material its surface has (FacetIntersection::material), where its form's operands don't name one; 0 (the
        // default) names none
        [[nodiscard]] UInt_32 getMaterial() const noexcept;

        void setMaterial(UInt_32 value) noexcept;

        AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox& aabb) const noexcept override;

        [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox& aabb) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

        // The form's own nearest intersection in the layer's space (the layer takes the operands' spans instead)
        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

    private:
        // owned where owned says so
        const Form* form;

        // The model matrix and its transposed inverse, where the transform turns, stretches or mirrors the form
        std::unique_ptr<const MFloat4x4[]> matrices;

        // Else the translation (x, y, z) and the reciprocal of the scale (w)
        Float4 offset;

        AxisAlignedBoundingBox bounding;
        bool cutout;
        bool placed;
        bool owned;
        UInt_32 material{};

        void place(const TransformInfo& transform);
    };
}
