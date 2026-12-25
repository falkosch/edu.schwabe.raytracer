#pragma once

#include "../Form.h"
#include "CSGOperand.h"
#include "CSGOperation.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Constructive solid geometry by ray classification (Roth 1982): the union, intersection or difference of two
    // solids, each placed by its own transform, from the spans of the ray's line inside them (Form::findSpans), as
    // exact as its operands. Operands are solids (Form::isSolid), CSG nodes among them, up to MaxDepth nodes deep. Its
    // surface is theirs where it bounds the combination: a subtracted operand's with its normals turned inwards. Its
    // intersections' node is the operand's form that is hit, its texture coordinates are that form's.
    class CSGNode : public Form
    {
    public:
        // Fewer than SpanBound::OperandBits, for the spans on the stack (two lists per node)
        static constexpr ASizeT MaxDepth = 16;

        // The node's cycles beyond its operands' spans: its lists, the merge and the hit's record; and those of each
        // operand it reaches beyond the operand's spans: the ray into its space, its bounds marked. Fitted to balanced
        // trees of 10 to 10^4 nodes (csg_benchmarks.cpp), whose estimates then lie within 0.55 to 1.6 of their rays'
        // cycles (with 40 and 0, which a single node's merge alone takes, a third to a quarter of them)
        static constexpr auto MergeCosts = static_cast<Float>(130);
        static constexpr auto OperandCosts = static_cast<Float>(30);

        CSGNode(CSGOperation operation, CSGOperand first, CSGOperand second) noexcept;

        ~CSGNode() override;

        [[nodiscard]] CSGOperation getOperation() const noexcept;

        [[nodiscard]] const CSGOperand& getFirst() const noexcept;

        [[nodiscard]] const CSGOperand& getSecond() const noexcept;

        // How many nodes deep it is: 1 where neither operand is a node
        [[nodiscard]] ASizeT getDepth() const noexcept;

        [[nodiscard]] bool isInfinite() const noexcept override;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        // One more than its operands' (in place of CSG nodes, layers may take more than a bit each)
        [[nodiscard]] ASizeT getOperandBits() const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        // Union: both operands' parts. Difference: the first's without the second. Intersection: either's part within
        // the other operand.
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

        // Its operands' spans' costs (Form::getSpanCosts) and OperandCosts, each weighed by the share of its rays that
        // reach the operand's bounds (their surface areas, as a tree's SAH weighs its nodes), and MergeCosts
        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
        CSGOperation operation;
        CSGOperand first;
        CSGOperand second;
        AxisAlignedBoundingBox bounding;
        ASizeT depth;
        ASizeT operandBits;
        bool infinite;

        // The first bound ahead whose face the ray's culling lets it see, within its reach: the ray that it is on (the
        // given one, or for too many spans at once one that starts farther along it, by offsetOut) and the bound there.
        // Returns whether there is one
        [[nodiscard]] bool
        findNearestBound(const RayCast& rayCast, RayCast& castOut, Float& offsetOut, SpanBound& hitOut) const noexcept;
    };
}
