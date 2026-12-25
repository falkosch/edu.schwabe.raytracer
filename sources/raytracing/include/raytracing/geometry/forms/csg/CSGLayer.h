#pragma once

#include "../../partitioning/KDTreeBuildParameters.h"
#include "../../partitioning/KDTreeRoot.h"
#include "../Form.h"
#include "CSGLayerOperand.h"

#include <memory>
#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Constructive solid geometry of many operands, a layer (Mostajabodaveh et al. 2017, "CSG Ray Tracing Revisited"):
    // the union of its positive solids without the union of its cutouts. A point is inside where it is inside a
    // positive and in no cutout; along the ray, the operands' span bounds count up and down as it enters and leaves
    // them (their Algorithm 1), events sorted by distance. The operands lie in a KD-tree (ObjectSAHKDTreeBalancer: each
    // whole in one leaf), which the ray traverses front to back. The events of the operands met so far are final up to
    // the nearest entry of the subtrees deferred, and the first of them that the ray's culling sees where the inside
    // begins or ends is the hit: a ray costs the operands along it up to its hit, not all of them. Its surface is the
    // operands' where it bounds the layer, a cutout's with its normals turned inwards; its intersections' node is the
    // form that is hit, its texture coordinates are that form's. Its operands are finite solids, CSG forms among them.
    class CSGLayer : public Form
    {
    public:
        // The events pending in the sweep: beyond them it looks again from where they end
        static constexpr ASizeT MaxEvents = 64;

        // The cycles of a ray that enters its bounds beyond its tree's SAH cost: the hit record, the events' setup
        // (csg_benchmarks.cpp: then the estimate is within a factor of 2 of the rays through the plates, up to 3 above
        // those into the box without 10^5 spheres, which stop early)
        static constexpr auto TraversalCosts = static_cast<Float>(250);

        explicit CSGLayer(std::vector<CSGLayerOperand> operands);

        ~CSGLayer() override;

        [[nodiscard]] std::span<const CSGLayerOperand> getOperands() const noexcept;

        // The tree over its operands, none without any
        [[nodiscard]] const KDTreeRoot* getTree() const noexcept;

        // The parameters its tree is built by: leaves of a few operands
        [[nodiscard]] static KDTreeBuildParameters treeParameters(ASizeT operandCount) noexcept;

        [[nodiscard]] bool isInfinite() const noexcept override;

        // Its positive solids' bounds
        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        // The bits of its operand's index, and those of the CSG forms among its operands
        [[nodiscard]] ASizeT getOperandBits() const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        // Its positive solids' parts of the material, without its cutouts
        void findMaterialSpans(
            const RayCast& rayCast, UInt_32 material, UInt_32 own, SpanList& spansOut
        ) const noexcept override;

        void spanIntersection(
            const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
        ) const noexcept override;

        // The operand's form's, brought into its space
        [[nodiscard]] SurfaceDifferentials spanDifferentials(
            const RayCast& rayCast, const SpanBound& bound, Float4& normalOut
        ) const noexcept override;

        // Those of the operand whose surface the ray hits, which it looks for once more: the hit's record doesn't name
        // it
        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        // Its tree's cost by the surface area heuristic, per ray through its root, plus TraversalCosts
        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
        std::vector<CSGLayerOperand> operands;
        std::unique_ptr<KDTreeRoot> tree;
        AxisAlignedBoundingBox bounding;
        Float costs;
        ASizeT indexBits;
        ASizeT operandBits;

        // The first bound ahead whose face the ray's culling lets it see, within its reach: the ray that it is on (the
        // given one, or for too many events at once one that starts farther along it, by offsetOut) and the bound
        // there. Returns whether there is one
        [[nodiscard]] bool
        findNearestBound(const RayCast& rayCast, RayCast& castOut, Float& offsetOut, SpanBound& hitOut) const noexcept;

        // Sweeps the events of the operands the ray meets, front to back, and hands each change of the inside to
        // onChange(bound, entering), which returns true where the sweep stops; returns where its events end.
        // material: of the positive solids only their parts of that material (own: the layer's own), nullptr for all
        template <typename OnChange>
        Float sweep(
            const RayCast& rayCast, const OnChange& onChange, const UInt_32* material = nullptr,
            UInt_32 own = Zero<UInt_32>()
        ) const noexcept;

        // The spans that a sweep's changes of the inside make
        void sweptSpans(const RayCast& rayCast, const UInt_32* material, UInt_32 own, SpanList& spansOut)
            const noexcept;
    };
}
