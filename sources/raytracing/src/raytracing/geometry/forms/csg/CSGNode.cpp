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

        [[nodiscard]] ASizeT depthOf(const CSGOperand& operand) noexcept
        {
            const auto* node = dynamic_cast<const CSGNode*>(&operand.getForm());
            return node ? node->getDepth() : Zero<ASizeT>();
        }

        // The operand's spans, its bounds marked with the operand (the bit of this node) and turned where it is
        // subtracted
        void operandSpans(
            const CSGOperand& operand, const UInt_32 bit, const bool subtracted, const RayCast& rayCast,
            SpanList& spansOut
        ) noexcept
        {
            const auto& form = operand.getForm();
            if (!form.isInfinite() && !overlaps(rayCast, operand.getBounding()))
            {
                return;
            }
            form.findSpans(operand.toFormSpace(rayCast), spansOut);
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
        SpanList firstSpans;
        operandSpans(first, Zero<UInt_32>(), false, rayCast, firstSpans);
        if (firstSpans.empty() && operation != CSGOperation::Union)
        {
            return;
        }
        SpanList secondSpans;
        operandSpans(second, One<UInt_32>(), operation == CSGOperation::Difference, rayCast, secondSpans);
        mergeSpans(operation, firstSpans, secondSpans, spansOut);
    }

    void CSGNode::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto& operand = (bound.operands & One<UInt_32>()) != 0 ? second : first;
        auto inner = bound;
        inner.operands >>= 1;
        operand.getForm().spanIntersection(operand.toFormSpace(rayCast), inner, intersectionOut);
        if (operand.isPlaced())
        {
            intersectionOut.msVertex = point(rayCast.ray, bound.distance);
            intersectionOut.vertex = intersectionOut.msVertex;
            intersectionOut.msSurfaceNormal = operand.toNodeSpace(intersectionOut.msSurfaceNormal);
            intersectionOut.surfaceNormal = intersectionOut.msSurfaceNormal;
            intersectionOut.smoothedNormal = operand.toNodeSpace(intersectionOut.smoothedNormal);
        }
    }

    Float CSGNode::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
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

            // the first bound ahead whose face isn't culled: an entry may lie at the start, an exit there is behind
            const SpanBound* hit = nullptr;
            auto known = true;
            for (const auto& span : spans)
            {
                if (span.entry.distance >= spans.knownUntil)
                {
                    known = false;
                    break;
                }
                if (!frontFacesCulled && span.entry.distance >= Zero<Float>())
                {
                    hit = &span.entry;
                    break;
                }
                if (span.exit.distance >= spans.knownUntil)
                {
                    known = false;
                    break;
                }
                if (!backFacesCulled && span.exit.distance > Zero<Float>())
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
                spanIntersection(cast, *hit, intersectionOut);
                if (hit->flipped)
                {
                    intersectionOut.msSurfaceNormal = -intersectionOut.msSurfaceNormal;
                    intersectionOut.surfaceNormal = -intersectionOut.surfaceNormal;
                    intersectionOut.smoothedNormal = -intersectionOut.smoothedNormal;
                }
                return offset + hit->distance;
            }
            known = known && !(spans.knownUntil < Infinity<Float>());
            if (known || outOfReach(cast, spans.knownUntil))
            {
                break;
            }

            // Too many spans for the lists: on from where they end, as a ray of its own (what it starts on lies behind)
            offset += spans.knownUntil;
            cast = RayCast(
                Ray(point(cast.ray, spans.knownUntil), cast.ray.direction), cast.cullingMask, Zero<Size2>(),
                cast.maxDistance - spans.knownUntil
            );
        }
        return rayCast.maxDistance;
    }

    Float CSGNode::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, originIntersection, intersectionOut);
    }

    Float CSGNode::getIndividualIntersectionCosts() const noexcept
    {
        return first.getForm().getIndividualIntersectionCosts() + second.getForm().getIndividualIntersectionCosts()
            + MergeCosts;
    }
}
