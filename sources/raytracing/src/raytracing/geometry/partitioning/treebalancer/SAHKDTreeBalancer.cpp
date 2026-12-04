#include "raytracing/geometry/partitioning/treebalancer/SAHKDTreeBalancer.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"

#include <algorithm>
#include <vector>

namespace raytracer
{
    SAHKDTreeBalancer::~SAHKDTreeBalancer() = default;

    void SAHKDTreeBalancer::testSplit(
        const KDTreeBuildParameters& parameters, const Float4& position, ASizeT axis,
        const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& parentBounding, Float& bestCost,
        KDTreePlane& bestPlane
    ) const
    {
        const auto splitCoordOnAxis = position[axis];
        const auto splitPlane = sampleSplittingPlane(axis, parentBounding, position);

        AxisAlignedBoundingBox leftBounding, rightBounding;
        KDTreeBounding::split(splitPlane, parentBounding, leftBounding, rightBounding);

        auto leftGeometry = PGeometryNodeList();
        std::copy_if(geometry.cbegin(), geometry.cend(), std::back_inserter(leftGeometry), [=](auto geometryNode)
        {
            return SAHKDTreeBalancer::geometryNodeBounding(*geometryNode).minimum[axis] <= splitCoordOnAxis;
        });

        leftBounding = clamp(leftBounding, KDTreeBounding::findMinimumBoundingOfGeometry(leftGeometry));
        if (isTerminal(parameters, Zero<ASizeT>(), leftBounding, leftGeometry))
        {
            return;
        }

        auto rightGeometry = PGeometryNodeList();
        std::copy_if(geometry.cbegin(), geometry.cend(), std::back_inserter(rightGeometry), [=](auto geometryNode)
        {
            return SAHKDTreeBalancer::geometryNodeBounding(*geometryNode).maximum[axis] >= splitCoordOnAxis;
        });

        rightBounding = clamp(rightBounding, KDTreeBounding::findMinimumBoundingOfGeometry(rightGeometry));
        if (isTerminal(parameters, Zero<ASizeT>(), rightBounding, rightGeometry))
        {
            return;
        }

        const auto splitCost =
            calculateSplitCost(parameters, parentBounding, leftBounding, rightBounding, leftGeometry, rightGeometry);

        const auto isBetter = splitCost < bestCost;
        bestCost = select(isBetter, splitCost, bestCost);
        bestPlane = select(isBetter, splitPlane, bestPlane);
    }

    void SAHKDTreeBalancer::sweepFindBestSplit(
        const KDTreeBuildParameters& parameters, ASizeT axis, const PGeometryNodeList& geometry,
        const std::vector<AxisAlignedBoundingBox>& boxes, const AxisAlignedBoundingBox& parentBounding,
        const std::vector<Float>& candidates, Float& bestCost, KDTreePlane& bestPlane
    ) const
    {
        const auto N = geometry.size();
        if (N == Zero<ASizeT>() || candidates.empty())
        {
            return;
        }

        std::vector<Float> costs(N);
        std::vector<IndexedValue> byMinimum(N), byMaximum(N);
        for (auto i = Zero<ASizeT>(); i < N; ++i)
        {
            costs[i] = geometry[i]->getIndividualIntersectionCosts();
            byMinimum[i] = IndexedValue(boxes[i].minimum[axis], i);
            byMaximum[i] = IndexedValue(boxes[i].maximum[axis], i);
        }
        sortByValue(byMinimum);
        sortByValue(byMaximum);

        // the candidates in ascending order, so that the sweep moves geometry from right to left only
        std::vector<IndexedValue> sortedCandidates(candidates.size());
        for (auto i = Zero<ASizeT>(); i < candidates.size(); ++i)
        {
            sortedCandidates[i] = IndexedValue(candidates[i], i);
        }
        sortByValue(sortedCandidates);

        // the bounds and costs of the geometry from each node on, in the order of their maxima
        std::vector<AxisAlignedBoundingBox> suffixBounds(N);
        std::vector<Float> suffixCosts(N);
        {
            auto bb = AxisAlignedBoundingBox();
            auto costSum = Zero<Float>();
            for (auto i = N; i > Zero<ASizeT>(); --i)
            {
                const auto node = byMaximum[i - 1].index;
                bb = extendBy(bb, boxes[node]);
                suffixBounds[i - 1] = bb;
                costSum += costs[node];
                suffixCosts[i - 1] = costSum;
            }
        }

        const auto parentSA = surfaceArea(parentBounding);
        const auto intersectionCostFactor = y(parameters.costParameters) / parentSA;
        const auto traversalCost = x(parameters.costParameters);
        const auto parentOffset = parentBounding.minimum[axis];
        const auto parentNorm = extents(parentBounding)[axis];

        // left of the split lies what starts up to it, right of it what ends from it on
        auto leftCount = Zero<ASizeT>(), rightStart = Zero<ASizeT>();
        auto leftGeometryBounds = AxisAlignedBoundingBox();
        auto leftGeometryCosts = Zero<Float>();
        auto bestCandidate = Zero<std::uint32_t>();
        for (auto i = Zero<ASizeT>(); i < sortedCandidates.size(); ++i)
        {
            const auto candidate = sortedCandidates[i];
            if (i > Zero<ASizeT>() && candidate.key == sortedCandidates[i - 1].key)
            {
                // the same split again
                continue;
            }
            for (; leftCount < N && byMinimum[leftCount].key <= candidate.key; ++leftCount)
            {
                const auto node = byMinimum[leftCount].index;
                leftGeometryBounds = extendBy(leftGeometryBounds, boxes[node]);
                leftGeometryCosts += costs[node];
            }
            for (; rightStart < N && byMaximum[rightStart].key < candidate.key; ++rightStart)
            {
            }
            if (leftCount == Zero<ASizeT>() || rightStart == N)
            {
                continue;
            }

            // children of up to maxNodesSize geometry nodes are fine: they become leaves

            const auto splitCoord = candidates[candidate.index];
            const auto leftSplitBB = AxisAlignedBoundingBox(
                parentBounding.minimum, replaceComponent(parentBounding.maximum, splitCoord, axis)
            );
            const auto leftBounding = clamp(leftSplitBB, leftGeometryBounds);

            if (anyTrue3(extents(leftBounding) < Epsilon<Float4>()))
            {
                continue;
            }

            const auto rightSplitBB = AxisAlignedBoundingBox(
                replaceComponent(parentBounding.minimum, splitCoord, axis), parentBounding.maximum
            );
            const auto rightBounding = clamp(rightSplitBB, suffixBounds[rightStart]);

            if (anyTrue3(extents(rightBounding) < Epsilon<Float4>()))
            {
                continue;
            }

            const auto leftCosts = One<Float>() + leftGeometryCosts;
            const auto rightCosts = One<Float>() + suffixCosts[rightStart];
            const auto splitCost =
                traversalCost + intersectionCostFactor * (surfaceArea(leftBounding) * leftCosts +
                    surfaceArea(rightBounding) * rightCosts);

            if (splitCost < bestCost || (splitCost == bestCost && candidate.index < bestCandidate))
            {
                bestCost = splitCost;
                bestCandidate = candidate.index;
                bestPlane = sampleSplittingPlane(axis, parentOffset, parentNorm, splitCoord);
            }
        }
    }

    const AxisAlignedBoundingBox SAHKDTreeBalancer::geometryNodeBounding(const GeometryNode& node) noexcept
    {
        return node.includeInBounding(AxisAlignedBoundingBox());
    }
}
