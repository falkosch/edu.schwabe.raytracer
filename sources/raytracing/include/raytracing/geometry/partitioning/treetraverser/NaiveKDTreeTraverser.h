#pragma once

#include "../KDTreeTraverser.h"

#include "raytracing/common/StatisticsCookie.h"

#include <array>
#include <cassert>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Depth-first traversal with an explicit stack: where the ray hits both children, one is traversed first and the
    // other is deferred until the first one's subtree is done. Nearest queries take the child whose box the ray enters
    // first, so a hit there shortens the ray before the other child's boxes are tested; any-hit queries take child A.
    // Where the ray hits neither child box, the subtree is skipped: child boxes are shrunk to their geometry, so a ray
    // can cross the parent box without reaching any of it.
    template <typename IntersectionInfoType>
    class NaiveKDTreeTraverser : public KDTreeTraverser<IntersectionInfoType>
    {
    public:
        ~NaiveKDTreeTraverser() override = default;

        [[nodiscard]] Float findNearestIntersection(
            const GeometryNodesTraverser<IntersectionInfoType>& geometryNodesTraverser, const KDTreeRoot& root,
            const RayCast& rayCast, const IntersectionInfoType* const originIntersection,
            IntersectionInfoType& intersectionOut
        ) const noexcept override
        {
            if (!overlaps(rayCast, root.rootBounding))
            {
                if (StatisticsCookie::current)
                {
                    ++StatisticsCookie::current->sceneRootOverlapMisses;
                }
                return rayCast.maxDistance;
            }

            if (StatisticsCookie::current)
            {
                ++StatisticsCookie::current->kdTreeNodesVisited;
            }
            RayCast rayCastOut = rayCast;

            std::array<KDTreeLink, KDTreeRoot::MaxDepth> deferred;
            auto deferredCount = ASizeT{0};
            KDTreeLink traversal = root.rootLink;

            while (true)
            {
                auto reachedLeaf = true;
                while (!KDTreeRoot::isLeaf(traversal))
                {
                    if (StatisticsCookie::current)
                    {
                        ++StatisticsCookie::current->kdTreeNodesVisited;
                    }
                    const KDTreeChildBoundings& boundings = root.childBoundings[traversal];
                    const KDTreeChildLinks& children = root.childLinks[traversal];
                    auto entryDistances = Float4();
                    const auto leftRightHit =
                        overlaps(rayCastOut, boundings.boundingA, boundings.boundingB, entryDistances);

                    if (allTrue(leftRightHit))
                    {
                        // The nearer child first (A on a tie), the other one once its subtree is done. A branch on
                        // purpose: it predicts well for coherent rays, and the CPU then loads the next node before
                        // this box test is done. A branchless select made coherent rays 6-8% slower (incoherent ones
                        // 2-4% faster), as every node visit then waits for the previous box test.
                        assert(deferredCount < deferred.size());
                        if (z(entryDistances) < x(entryDistances))
                        {
                            deferred[deferredCount++] = children.childA;
                            traversal = children.childB;
                        }
                        else
                        {
                            deferred[deferredCount++] = children.childB;
                            traversal = children.childA;
                        }
                        continue;
                    }

                    if (!anyTrue(leftRightHit))
                    {
                        // neither child box is hit (or both lie beyond the current hit): skip this subtree
                        reachedLeaf = false;
                        break;
                    }

                    // select one of the nodes as next iteration step
                    traversal = x(leftRightHit) ? children.childA : children.childB;
                }

                // At a leaf node, its geometry nodes are tested for intersection. A hit shortens rayCastOut, which
                // prunes the deferred children.
                if (reachedLeaf)
                {
                    rayCastOut.maxDistance = geometryNodesTraverser.findNearestIntersection(
                        root.geometryOf(traversal), rayCastOut, originIntersection, intersectionOut
                    );
                }

                if (deferredCount == 0)
                {
                    return rayCastOut.maxDistance;
                }
                traversal = deferred[--deferredCount];
            }
        }

        [[nodiscard]] Float findAnyIntersection(
            const GeometryNodesTraverser<IntersectionInfoType>& geometryNodesTraverser, const KDTreeRoot& root,
            const RayCast& rayCast, const IntersectionInfoType* const originIntersection,
            IntersectionInfoType& intersectionOut
        ) const noexcept override
        {
            if (!overlaps(rayCast, root.rootBounding))
            {
                if (StatisticsCookie::current)
                {
                    ++StatisticsCookie::current->sceneRootOverlapMisses;
                }
                return rayCast.maxDistance;
            }

            if (StatisticsCookie::current)
            {
                ++StatisticsCookie::current->kdTreeNodesVisited;
            }
            RayCast rayCastOut = rayCast;

            std::array<KDTreeLink, KDTreeRoot::MaxDepth> deferred;
            auto deferredCount = ASizeT{0};
            KDTreeLink traversal = root.rootLink;

            while (true)
            {
                auto reachedLeaf = true;
                while (!KDTreeRoot::isLeaf(traversal))
                {
                    if (StatisticsCookie::current)
                    {
                        ++StatisticsCookie::current->kdTreeNodesVisited;
                    }
                    const KDTreeChildBoundings& boundings = root.childBoundings[traversal];
                    const KDTreeChildLinks& children = root.childLinks[traversal];
                    const auto leftRightHit = overlaps(rayCastOut, boundings.boundingA, boundings.boundingB);

                    if (allTrue(leftRightHit))
                    {
                        // child A first, child B once A's subtree is done
                        assert(deferredCount < deferred.size());
                        deferred[deferredCount++] = children.childB;
                        traversal = children.childA;
                        continue;
                    }

                    if (!anyTrue(leftRightHit))
                    {
                        // neither child box is hit (or both lie beyond the current hit): skip this subtree
                        reachedLeaf = false;
                        break;
                    }

                    // select one of the nodes as next iteration step
                    traversal = x(leftRightHit) ? children.childA : children.childB;
                }

                // At a leaf node, its geometry nodes are tested for intersection.
                if (reachedLeaf)
                {
                    rayCastOut.maxDistance = geometryNodesTraverser.findAnyIntersection(
                        root.geometryOf(traversal), rayCastOut, originIntersection, intersectionOut
                    );
                }

                // short circuit on the first hit
                if (!outOfReach(rayCast, rayCastOut.maxDistance) || deferredCount == 0)
                {
                    return rayCastOut.maxDistance;
                }
                traversal = deferred[--deferredCount];
            }
        }
    };
}
