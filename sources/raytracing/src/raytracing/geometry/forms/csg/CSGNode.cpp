#include "raytracing/geometry/forms/csg/CSGNode.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/csg/merge_spans.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // How often a CSG node looks on beyond the spans its lists could hold, before it gives up
        constexpr ASizeT MaxLooks = 64;

        // The share of the node's rays that reach the operand's bounds (the node skips the operand for the others), by
        // their surface areas as a tree's SAH takes them: of the operand's bounds the part within the node's, all where
        // either is infinite
        [[nodiscard]] Float reachedShare(
            const CSGOperand& operand, const AxisAlignedBoundingBox& bounding, const bool infinite
        ) noexcept
        {
            const auto area = surfaceArea(bounding);
            if (infinite || operand.getForm().isInfinite() || !(area > Zero<Float>()))
            {
                return One<Float>();
            }
            const auto& bounds = operand.getBounding();
            const auto low = max(bounds.minimum, bounding.minimum);
            const auto high = min(bounds.maximum, bounding.maximum);
            if (anyTrue(high < low))
            {
                return Zero<Float>();
            }
            return min(surfaceArea(AxisAlignedBoundingBox(low, high)) / area, One<Float>());
        }

        [[nodiscard]] ASizeT depthOf(const CSGOperand& operand) noexcept
        {
            const auto* node = dynamic_cast<const CSGNode*>(&operand.getForm());
            return node ? node->getDepth() : Zero<ASizeT>();
        }

        // The operand's spans, its bounds marked with the operand (the bit of this node) and turned where it is
        // subtracted. A ray that starts on the node (on an operand that borrows its form) starts on that operand's form
        // as far as it can tell. material: only the spans of its part of that material (Form::findMaterialSpans; own:
        // the node's own), nullptr for all.
        void operandSpans(
            const CSGOperand& operand, const UInt_32 bit, const bool subtracted, const RayCast& rayCast,
            const bool startsOnNode, SpanList& spansOut, const UInt_32* const material = nullptr,
            const UInt_32 own = Zero<UInt_32>()
        ) noexcept
        {
            const auto& form = operand.getForm();
            if (!form.isInfinite() && !overlaps(rayCast, operand.getBounding()))
            {
                return;
            }
            auto cast = operand.toFormSpace(rayCast);
            if (startsOnNode && operand.isBorrowed())
            {
                cast.originIds = Size2(x(cast.originIds), reinterpret_cast<ASizeT>(&form));
            }
            if (material)
            {
                form.findMaterialSpans(
                    cast, *material, operand.getMaterial() != 0 ? operand.getMaterial() : own, spansOut
                );
            }
            else
            {
                form.findSpans(cast, spansOut);
            }
            for (auto& span : spansOut)
            {
                for (auto* bound : {&span.entry, &span.exit})
                {
                    bound->operands = bound->operands << 1 | bit;
                    bound->flipped = bound->flipped != subtracted;
                }
            }
        }
    }

    CSGNode::CSGNode(const CSGOperation operationIn, CSGOperand firstIn, CSGOperand secondIn) noexcept
        : operation(operationIn), first(std::move(firstIn)), second(std::move(secondIn)),
          depth(One<ASizeT>() + max(depthOf(first), depthOf(second))),
          operandBits(One<ASizeT>() + max(first.getForm().getOperandBits(), second.getForm().getOperandBits())),
          infinite()
    {
        assert(depth <= MaxDepth);
        assert(operandBits <= SpanBound::OperandBits);
        const auto firstInfinite = first.getForm().isInfinite();
        const auto secondInfinite = second.getForm().isInfinite();
        switch (operation)
        {
        case CSGOperation::Union:
            infinite = firstInfinite || secondInfinite;
            bounding = extendBy(first.getBounding(), second.getBounding());
            break;
        case CSGOperation::Intersection:
            infinite = firstInfinite && secondInfinite;
            bounding = firstInfinite    ? second.getBounding()
                       : secondInfinite ? first.getBounding()
                                        : clamp(first.getBounding(), second.getBounding());
            break;
        case CSGOperation::Difference:
            infinite = firstInfinite;
            bounding = first.getBounding();
            break;
        }
    }

    CSGNode::~CSGNode() = default;

    CSGOperation CSGNode::getOperation() const noexcept
    {
        return operation;
    }

    const CSGOperand& CSGNode::getFirst() const noexcept
    {
        return first;
    }

    const CSGOperand& CSGNode::getSecond() const noexcept
    {
        return second;
    }

    ASizeT CSGNode::getDepth() const noexcept
    {
        return depth;
    }

    bool CSGNode::isInfinite() const noexcept
    {
        return infinite;
    }

    AxisAlignedBoundingBox CSGNode::getBounding() const noexcept
    {
        return bounding;
    }

    ASizeT CSGNode::getFaceCount() const noexcept
    {
        return first.getForm().getFaceCount() + second.getForm().getFaceCount();
    }

    bool CSGNode::isSolid() const noexcept
    {
        return true;
    }

    ASizeT CSGNode::getOperandBits() const noexcept
    {
        return operandBits;
    }

    void CSGNode::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        const auto startsOnNode = y(rayCast.originIds) == reinterpret_cast<ASizeT>(this);
        SpanList firstSpans;
        operandSpans(first, Zero<UInt_32>(), false, rayCast, startsOnNode, firstSpans);
        if (firstSpans.empty() && operation != CSGOperation::Union)
        {
            // (none as far as they are known: a full list may have ended before the first that counts)
            spansOut.knownUntil = min(spansOut.knownUntil, firstSpans.knownUntil);
            return;
        }
        SpanList secondSpans;
        operandSpans(
            second, One<UInt_32>(), operation == CSGOperation::Difference, rayCast, startsOnNode, secondSpans
        );
        mergeSpans(operation, firstSpans, secondSpans, spansOut);
    }

    void CSGNode::findMaterialSpans(
        const RayCast& rayCast, const UInt_32 material, const UInt_32 own, SpanList& spansOut
    ) const noexcept
    {
        const auto startsOnNode = y(rayCast.originIds) == reinterpret_cast<ASizeT>(this);
        SpanList firstPart;
        operandSpans(first, Zero<UInt_32>(), false, rayCast, startsOnNode, firstPart, &material, own);
        if (operation == CSGOperation::Difference)
        {
            if (firstPart.empty())
            {
                spansOut.knownUntil = min(spansOut.knownUntil, firstPart.knownUntil);
                return;
            }
            SpanList secondSpans;
            operandSpans(second, One<UInt_32>(), true, rayCast, startsOnNode, secondSpans);
            mergeSpans(operation, firstPart, secondSpans, spansOut);
            return;
        }
        SpanList secondPart;
        operandSpans(second, One<UInt_32>(), false, rayCast, startsOnNode, secondPart, &material, own);
        if (operation == CSGOperation::Union)
        {
            mergeSpans(operation, firstPart, secondPart, spansOut);
            return;
        }
        // an intersection: either's part within the other operand
        SpanList firstWithin;
        firstWithin.knownUntil = firstPart.knownUntil;
        if (!firstPart.empty())
        {
            SpanList secondSpans;
            operandSpans(second, One<UInt_32>(), false, rayCast, startsOnNode, secondSpans);
            mergeSpans(operation, firstPart, secondSpans, firstWithin);
        }
        SpanList secondWithin;
        secondWithin.knownUntil = secondPart.knownUntil;
        if (!secondPart.empty())
        {
            SpanList firstSpans;
            operandSpans(first, Zero<UInt_32>(), false, rayCast, startsOnNode, firstSpans);
            mergeSpans(operation, firstSpans, secondPart, secondWithin);
        }
        mergeSpans(CSGOperation::Union, firstWithin, secondWithin, spansOut);
    }

    void CSGNode::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto& operand = (bound.operands & One<UInt_32>()) != 0 ? second : first;
        auto inner = bound;
        inner.operands >>= 1;
        intersectionOut.material = Zero<UInt_32>();
        operand.getForm().spanIntersection(operand.toFormSpace(rayCast), inner, intersectionOut);
        // the innermost operand that names a material gives it
        if (intersectionOut.material == 0)
        {
            intersectionOut.material = operand.getMaterial();
        }
        if (operand.isPlaced())
        {
            intersectionOut.msVertex = point(rayCast.ray, bound.distance);
            intersectionOut.vertex = intersectionOut.msVertex;
            intersectionOut.msSurfaceNormal = operand.toNodeSpace(intersectionOut.msSurfaceNormal);
            intersectionOut.surfaceNormal = intersectionOut.msSurfaceNormal;
            intersectionOut.smoothedNormal = operand.toNodeSpace(intersectionOut.smoothedNormal);
        }
        // a borrowed form's surface may be the other operand's too: the hit is on the node, which a ray from there
        // tells its borrowed operands
        if (operand.isBorrowed())
        {
            intersectionOut.node = this;
        }
    }

    SurfaceDifferentials CSGNode::spanDifferentials(
        const RayCast& rayCast, const SpanBound& bound, Float4& normalOut
    ) const noexcept
    {
        const auto& operand = (bound.operands & One<UInt_32>()) != 0 ? second : first;
        auto inner = bound;
        inner.operands >>= 1;
        Float4 normal;
        const auto differentials = operand.getForm().spanDifferentials(operand.toFormSpace(rayCast), inner, normal);
        normalOut = operand.toNodeSpace(normal);
        return operand.toNodeSpace(differentials, normal);
    }

    bool CSGNode::findNearestBound(
        const RayCast& rayCast, RayCast& castOut, Float& offsetOut, SpanBound& hitOut
    ) const noexcept
    {
        const auto frontFacesCulled = frontfaceCulled(rayCast);
        const auto backFacesCulled = backfaceCulled(rayCast);
        auto cast = rayCast;
        auto offset = Zero<Float>();
        for (auto look = Zero<ASizeT>(); look < MaxLooks; ++look)
        {
            SpanList spans;
            findSpans(cast, spans);

            // the first bound ahead whose face isn't culled or cut out: an entry may lie at the start, an exit there is
            // behind
            const SpanBound* hit = nullptr;
            auto known = true;
            for (const auto& span : spans)
            {
                if (span.entry.distance >= spans.knownUntil)
                {
                    known = false;
                    break;
                }
                if (!frontFacesCulled && !span.entry.cutOut && span.entry.distance >= Zero<Float>())
                {
                    hit = &span.entry;
                    break;
                }
                if (span.exit.distance >= spans.knownUntil)
                {
                    known = false;
                    break;
                }
                if (!backFacesCulled && !span.exit.cutOut && span.exit.distance > Zero<Float>())
                {
                    hit = &span.exit;
                    break;
                }
            }
            if (hit)
            {
                if (outOfReach(cast, hit->distance) || !(hit->distance < Infinity<Float>()))
                {
                    break;
                }
                castOut = cast;
                offsetOut = offset;
                hitOut = *hit;
                return true;
            }
            known = known && !(spans.knownUntil < Infinity<Float>());
            if (known || outOfReach(cast, spans.knownUntil))
            {
                break;
            }

            // Too many spans for the lists: on from just before where they end, as a ray of its own (what it starts on
            // lies behind)
            const auto from = beforeCrossing(spans.knownUntil);
            offset += from;
            cast = RayCast(
                Ray(point(cast.ray, from), cast.ray.direction), cast.cullingMask, Zero<Size2>(), cast.maxDistance - from
            );
        }
        return false;
    }

    SurfaceDifferentials CSGNode::differentialsAt(const RayCast& rayCast, const FacetIntersection&) const noexcept
    {
        auto cast = rayCast;
        auto offset = Zero<Float>();
        SpanBound hit;
        if (!findNearestBound(rayCast, cast, offset, hit))
        {
            return {};
        }
        Float4 normal;
        auto differentials = spanDifferentials(cast, hit, normal);
        // where the bound turns the normal around, the surface curves the other way
        differentials.curvature = hit.flipped ? -differentials.curvature : differentials.curvature;
        return differentials;
    }

    Float CSGNode::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        auto cast = rayCast;
        auto offset = Zero<Float>();
        SpanBound hit;
        if (!findNearestBound(rayCast, cast, offset, hit))
        {
            return rayCast.maxDistance;
        }
        spanIntersection(cast, hit, intersectionOut);
        if (hit.flipped)
        {
            intersectionOut.msSurfaceNormal = -intersectionOut.msSurfaceNormal;
            intersectionOut.surfaceNormal = -intersectionOut.surfaceNormal;
            intersectionOut.smoothedNormal = -intersectionOut.smoothedNormal;
        }
        return offset + hit.distance;
    }

    Float CSGNode::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, originIntersection, intersectionOut);
    }

    Float CSGNode::getIndividualIntersectionCosts() const noexcept
    {
        return reachedShare(first, bounding, infinite) * (OperandCosts + first.getForm().getSpanCosts())
            + reachedShare(second, bounding, infinite) * (OperandCosts + second.getForm().getSpanCosts()) + MergeCosts;
    }
}
