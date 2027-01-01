#include "raytracing/geometry/forms/csg/CSGLayer.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/csg/merge_spans.h"
#include "raytracing/geometry/partitioning/KDTreeBalancer.h"
#include "raytracing/geometry/partitioning/KDTreeNode.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>

namespace raytracer
{
    namespace
    {
        // How often a layer looks on beyond the events it could hold, before it gives up
        constexpr ASizeT MaxLooks = 64;

        // A node of its tree with at most this many operands is a leaf, above that the SAH decides (csg_benchmarks.cpp:
        // with 1, 2 and 4 the rays take about as long, the trees of 4 a quarter less memory than those of 2)
        constexpr ASizeT LeafSize = 4;

        // A bound of an operand's span, where the ray enters or leaves the operand
        struct Event
        {
            // the operand's index in the low bits of its operands, flipped for a cutout
            SpanBound bound;
            bool entry;
            bool cutout;
        };

        // The events not yet taken, in their order along the ray (equal ones in the order they came), as many as fit:
        // beyond those left out, events are missing (knownUntil)
        class Events
        {
        public:
            // From here on, events may be missing: positive infinity where all fitted
            Float knownUntil = Infinity<Float>();

            [[nodiscard]] bool empty() const noexcept
            {
                return next == count;
            }

            [[nodiscard]] const Event& front() const noexcept
            {
                return events[next];
            }

            // Takes the first one, which stays where it is until the next add
            void pop() noexcept
            {
                ++next;
            }

            void add(const Event& event) noexcept
            {
                if (!(event.bound.distance < knownUntil))
                {
                    return;
                }
                if (count == CSGLayer::MaxEvents && next > Zero<ASizeT>())
                {
                    for (auto i = next; i < count; ++i)
                    {
                        events[i - next] = events[i];
                    }
                    count -= next;
                    next = Zero<ASizeT>();
                }
                if (count == CSGLayer::MaxEvents)
                {
                    // the farthest one is left out, and with it whatever lies as far
                    if (event.bound.distance >= events[count - One<ASizeT>()].bound.distance)
                    {
                        knownUntil = event.bound.distance;
                        return;
                    }
                    knownUntil = events[count - One<ASizeT>()].bound.distance;
                    while (count > next && events[count - One<ASizeT>()].bound.distance >= knownUntil)
                    {
                        --count;
                    }
                }
                auto position = count++;
                for (; position > next && event.bound.distance < events[position - One<ASizeT>()].bound.distance;
                       --position)
                {
                    events[position] = events[position - One<ASizeT>()];
                }
                events[position] = event;
            }

        private:
            std::array<Event, CSGLayer::MaxEvents> events;
            ASizeT next = Zero<ASizeT>();
            ASizeT count = Zero<ASizeT>();
        };
    }

    CSGLayer::CSGLayer(std::vector<CSGLayerOperand> operandsIn)
        : operands(std::move(operandsIn)), costs(TraversalCosts), indexBits(), operandBits()
    {
        indexBits = operands.size() > One<ASizeT>() ? static_cast<ASizeT>(std::bit_width(operands.size() - 1))
                                                    : Zero<ASizeT>();
        auto innerBits = Zero<ASizeT>();
        for (const auto& operand : operands)
        {
            innerBits = std::max(innerBits, operand.getForm().getOperandBits());
            if (!operand.isCutout())
            {
                bounding = extendBy(bounding, operand.getBounding());
            }
        }
        operandBits = indexBits + innerBits;
        assert(operandBits <= SpanBound::OperandBits);
        if (operands.empty())
        {
            return;
        }

        PGeometryNodeList nodes;
        nodes.reserve(operands.size());
        for (auto& operand : operands)
        {
            nodes.push_back(&operand);
        }
        const auto parameters = treeParameters(operands.size());
        tree = std::make_unique<KDTreeRoot>();
        auto pointerTree = KDTreeNode();
        ObjectSAHKDTreeBalancer().build(nodes, parameters, pointerTree, *tree);
        if (const auto area = surfaceArea(tree->rootBounding); area > Zero<Float>())
        {
            costs += tree->cost(parameters) / area;
        }
    }

    CSGLayer::~CSGLayer() = default;

    std::span<const CSGLayerOperand> CSGLayer::getOperands() const noexcept
    {
        return operands;
    }

    const KDTreeRoot* CSGLayer::getTree() const noexcept
    {
        return tree.get();
    }

    KDTreeBuildParameters CSGLayer::treeParameters(const ASizeT operandCount) noexcept
    {
        auto parameters = KDTreeBalancer::buildParameters(operandCount);
        parameters.maxNodesSize = LeafSize;
        return parameters;
    }

    bool CSGLayer::isInfinite() const noexcept
    {
        return false;
    }

    AxisAlignedBoundingBox CSGLayer::getBounding() const noexcept
    {
        return bounding;
    }

    ASizeT CSGLayer::getFaceCount() const noexcept
    {
        auto faces = Zero<ASizeT>();
        for (const auto& operand : operands)
        {
            faces += operand.getForm().getFaceCount();
        }
        return faces;
    }

    bool CSGLayer::isSolid() const noexcept
    {
        return true;
    }

    ASizeT CSGLayer::getOperandBits() const noexcept
    {
        return operandBits;
    }

    template <typename OnChange>
    Float CSGLayer::sweep(
        const RayCast& rayCast, const OnChange& onChange, const UInt_32* const material, const UInt_32 own
    ) const noexcept
    {
        if (!tree || !primitives::overlaps(rayCast, bounding))
        {
            return Infinity<Float>();
        }

        Events events;
        auto positives = Zero<Int>();
        auto cutouts = Zero<Int>();
        const auto startsOnLayer = y(rayCast.originIds) == reinterpret_cast<ASizeT>(this);

        // Takes the events before until in their order, true where onChange stops the sweep. At a distance where
        // several operands cross, the inside changes by all of them: the first crossing that goes its way stands for
        // them (a positive's entry or a cutout's exit enters the layer, the others leave it), one whose surface is
        // there before one that is cut out. Crossings within sameCrossing count as at one distance, as the nodes' merge
        // takes them: those that lie that close before until wait for what may cross there in the subtrees behind it
        // (whose boxes begin at their crossings but for rounding).
        const auto take = [&](const Float until)
        {
            const auto end = events.knownUntil;
            while (!events.empty() && events.front().bound.distance < end)
            {
                const auto distance = events.front().bound.distance;
                // (an operand the ray starts in: negative infinity, whose sum with its tolerance is no number, so it
                // waited until nothing was deferred, and the ray paid for every operand along it)
                if (!(distance == NegativeInfinity<Float>()
                    || distance + Two<Float>() * sameCrossing(distance) < until || until == Infinity<Float>()))
                {
                    break;
                }
                const auto before = positives > Zero<Int>() && cutouts == Zero<Int>();
                const Event* entering = nullptr;
                const Event* leaving = nullptr;
                do
                {
                    const auto& event = events.front();
                    auto& count = event.cutout ? cutouts : positives;
                    count += event.entry ? One<Int>() : NegativeOne<Int>();
                    auto& first = event.entry != event.cutout ? entering : leaving;
                    first = first && !(first->bound.cutOut && !event.bound.cutOut) ? first : &event;
                    events.pop();
                }
                while (!events.empty() && events.front().bound.distance < end
                       && (events.front().bound.distance == distance
                           || events.front().bound.distance <= distance + sameCrossing(distance)));
                if (const auto after = positives > Zero<Int>() && cutouts == Zero<Int>();
                    before != after && onChange(after ? entering->bound : leaving->bound, after))
                {
                    return true;
                }
            }
            return false;
        };

        // Front to back through the tree: the nearer child first, the other one deferred. The leaves' boxes overlap,
        // so the events met are final up to the nearest entry of a subtree deferred, the frontier. After a leaf, the
        // nearest subtree deferred comes next, not the latest (a large positive deferred beside a subtree of many
        // cutouts would hold the frontier back until the ray had passed all of them); beyond MaxDepth subtrees
        // deferred the latest, as a stack takes them, so that there are at most twice as many.
        const auto& root = *tree;
        struct Deferred
        {
            KDTreeLink link;
            Float entry;
        };
        std::array<Deferred, 2 * KDTreeRoot::MaxDepth + 2> deferred;
        auto deferredCount = Zero<ASizeT>();
        auto link = root.rootLink;
        if (!primitives::overlaps(rayCast, root.rootBounding))
        {
            return Infinity<Float>();
        }
        while (true)
        {
            if (KDTreeRoot::isLeaf(link))
            {
                for (const auto* node : root.geometryOf(link))
                {
                    const auto& operand = static_cast<const CSGLayerOperand&>(*node);
                    if (!primitives::overlaps(rayCast, operand.getBounding()))
                    {
                        continue;
                    }
                    SpanList spans;
                    auto cast = operand.toFormSpace(rayCast);
                    if (startsOnLayer && operand.isBorrowed())
                    {
                        // the ray starts on an operand that borrows its form, maybe on this one
                        cast.originIds = Size2(x(cast.originIds), reinterpret_cast<ASizeT>(&operand.getForm()));
                    }
                    const auto cutout = operand.isCutout();
                    if (material && !cutout)
                    {
                        operand.getForm().findMaterialSpans(
                            cast, *material, operand.getMaterial() != 0 ? operand.getMaterial() : own, spans
                        );
                    }
                    else
                    {
                        operand.getForm().findSpans(cast, spans);
                    }
                    events.knownUntil = min(events.knownUntil, spans.knownUntil);
                    const auto index = static_cast<UInt_32>(&operand - operands.data());
                    for (const auto& span : spans)
                    {
                        auto entry = span.entry;
                        entry.operands = entry.operands << indexBits | index;
                        entry.flipped = entry.flipped != cutout;
                        events.add(Event{entry, true, cutout});
                        auto exit = span.exit;
                        exit.operands = exit.operands << indexBits | index;
                        exit.flipped = exit.flipped != cutout;
                        events.add(Event{exit, false, cutout});
                    }
                }
                auto frontier = Infinity<Float>();
                for (auto i = Zero<ASizeT>(); i < deferredCount; ++i)
                {
                    frontier = min(frontier, deferred[i].entry);
                }
                if (take(frontier))
                {
                    return events.knownUntil;
                }
            }
            else
            {
                const auto& [boundingA, boundingB] = root.childBoundings[link];
                const auto& [childA, childB] = root.childLinks[link];
                auto entries = Float4();
                const auto hits = primitives::overlaps(rayCast, boundingA, boundingB, entries);
                if (allTrue(hits))
                {
                    assert(deferredCount < deferred.size());
                    if (z(entries) < x(entries))
                    {
                        deferred[deferredCount++] = Deferred{childA, x(entries)};
                        link = childB;
                    }
                    else
                    {
                        deferred[deferredCount++] = Deferred{childB, z(entries)};
                        link = childA;
                    }
                    continue;
                }
                if (anyTrue(hits))
                {
                    link = x(hits) ? childA : childB;
                    continue;
                }
            }
            if (deferredCount == Zero<ASizeT>())
            {
                break;
            }
            auto next = deferredCount - One<ASizeT>();
            if (deferredCount <= KDTreeRoot::MaxDepth)
            {
                for (auto i = Zero<ASizeT>(); i + One<ASizeT>() < deferredCount; ++i)
                {
                    next = deferred[i].entry < deferred[next].entry ? i : next;
                }
            }
            link = deferred[next].link;
            --deferredCount;
            for (auto i = next; i < deferredCount; ++i)
            {
                deferred[i] = deferred[i + One<ASizeT>()];
            }
        }
        (void)take(Infinity<Float>());
        return events.knownUntil;
    }

    void CSGLayer::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        sweptSpans(rayCast, nullptr, Zero<UInt_32>(), spansOut);
    }

    void CSGLayer::findMaterialSpans(
        const RayCast& rayCast, const UInt_32 material, const UInt_32 own, SpanList& spansOut
    ) const noexcept
    {
        sweptSpans(rayCast, &material, own, spansOut);
    }

    void CSGLayer::sweptSpans(
        const RayCast& rayCast, const UInt_32* const material, const UInt_32 own, SpanList& spansOut
    ) const noexcept
    {
        auto entry = SpanBound{};
        auto inside = false;
        const auto known = sweep(rayCast, [&](const SpanBound& bound, const bool entering)
        {
            inside = entering;
            if (entering)
            {
                entry = bound;
            }
            else if (bound.distance > Zero<Float>())
            {
                spansOut.add(entry, bound);
            }
            // beyond what the list holds, nothing more is known
            return spansOut.knownUntil < Infinity<Float>();
        }, material, own);
        if (spansOut.knownUntil < Infinity<Float>())
        {
            return;
        }
        if (inside)
        {
            // the inside goes on beyond the events known: the exit is unknown, at their end
            spansOut.add(entry, SpanBound{known, Zero<UInt_32>(), Zero<UInt_32>(), false, false});
        }
        spansOut.knownUntil = min(spansOut.knownUntil, known);
    }

    void CSGLayer::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto& operand = operands[bound.operands & ((One<UInt_32>() << indexBits) - One<UInt_32>())];
        auto inner = bound;
        inner.operands >>= indexBits;
        intersectionOut.material = Zero<UInt_32>();
        operand.getForm().spanIntersection(operand.toFormSpace(rayCast), inner, intersectionOut);
        operand.toLayerSpace(rayCast, bound.distance, intersectionOut);
        // the innermost operand that names a material gives it
        if (intersectionOut.material == 0)
        {
            intersectionOut.material = operand.getMaterial();
        }
        // a borrowed form is other operands' too: the hit is on the layer, which a ray from there tells its borrowed
        // operands
        if (operand.isBorrowed())
        {
            intersectionOut.node = this;
        }
    }

    SurfaceDifferentials CSGLayer::spanDifferentials(
        const RayCast& rayCast, const SpanBound& bound, Float4& normalOut
    ) const noexcept
    {
        const auto& operand = operands[bound.operands & ((One<UInt_32>() << indexBits) - One<UInt_32>())];
        auto inner = bound;
        inner.operands >>= indexBits;
        Float4 normal;
        const auto differentials = operand.getForm().spanDifferentials(operand.toFormSpace(rayCast), inner, normal);
        normalOut = operand.toLayerSpace(normal);
        return operand.toLayerSpace(differentials, normal);
    }

    bool CSGLayer::findNearestBound(
        const RayCast& rayCast, RayCast& castOut, Float& offsetOut, SpanBound& hitOut
    ) const noexcept
    {
        const auto frontFacesCulled = frontfaceCulled(rayCast);
        const auto backFacesCulled = backfaceCulled(rayCast);
        auto cast = rayCast;
        auto offset = Zero<Float>();
        for (auto look = Zero<ASizeT>(); look < MaxLooks; ++look)
        {
            // the first change ahead whose face isn't culled or cut out: an entry may lie at the start, an exit there
            // is behind
            auto hit = SpanBound{};
            auto found = false;
            const auto known = sweep(cast, [&](const SpanBound& bound, const bool entering)
            {
                if (bound.cutOut
                    || (entering ? frontFacesCulled || bound.distance < Zero<Float>()
                                 : backFacesCulled || !(bound.distance > Zero<Float>())))
                {
                    return outOfReach(cast, bound.distance);
                }
                hit = bound;
                found = true;
                return true;
            });
            if (found)
            {
                if (outOfReach(cast, hit.distance) || !(hit.distance < Infinity<Float>()))
                {
                    break;
                }
                castOut = cast;
                offsetOut = offset;
                hitOut = hit;
                return true;
            }
            if (!(known < Infinity<Float>()) || outOfReach(cast, known))
            {
                break;
            }

            // Too many events at once: on from just before where they end, as a ray of its own (what it starts on lies
            // behind)
            const auto from = beforeCrossing(known);
            offset += from;
            cast = RayCast(
                Ray(point(cast.ray, from), cast.ray.direction), cast.cullingMask, Zero<Size2>(), cast.maxDistance - from
            );
        }
        return false;
    }

    SurfaceDifferentials CSGLayer::differentialsAt(const RayCast& rayCast, const FacetIntersection&) const noexcept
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

    Float CSGLayer::findNearestIntersection(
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

    Float CSGLayer::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, originIntersection, intersectionOut);
    }

    Float CSGLayer::getIndividualIntersectionCosts() const noexcept
    {
        return costs;
    }
}
