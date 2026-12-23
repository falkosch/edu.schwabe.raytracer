#include "query_result.h"

#include "counting_leaf_traverser.h"

#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/meshes/MeshGeometryNode.h>

namespace benchmarks
{
    QueryResult countQuery(
        const Query query, const Mesh& mesh, const KDTreeTraverser<FacetIntersection>& traverser,
        const std::vector<RayCast>& rayCasts
    ) noexcept
    {
        auto result = QueryResult();
        auto intersection = FacetIntersection();

        auto statistics = StatisticsCookie();
        StatisticsCookie::current = &statistics;
        for (const auto& rayCast : rayCasts)
        {
            if (const auto distance = trace(query, mesh, rayCast, intersection); distance < rayCast.maxDistance)
            {
                ++result.hits;
                if (query == Query::Nearest)
                {
                    if (const auto* facetNode = dynamic_cast<const MeshGeometryNode*>(intersection.node))
                    {
                        result.facetIndexSum += facetNode->index();
                    }
                    else
                    {
                        ++result.hitsWithoutFacet;
                    }
                    result.distanceSum += distance;
                }
                else if (query == Query::Spans)
                {
                    result.distanceSum += distance;
                }
            }
        }
        StatisticsCookie::current = nullptr;
        result.kdTreeNodesVisited = statistics.kdTreeNodesVisited;

        const auto counting = CountingLeafTraverser(mesh);
        const auto& graph = *mesh.getGraph();
        // for the counts: the distances are the ones above
        for (const auto& rayCast : rayCasts)
        {
            if (query == Query::Nearest)
            {
                (void)traverser.findNearestIntersection(counting, graph, rayCast, nullptr, intersection);
            }
            else
            {
                (void)traverser.findAnyIntersection(counting, graph, rayCast, nullptr, intersection);
            }
        }
        result.leafVisits = counting.leafVisits;
        result.facetsInVisitedLeaves = counting.facetsInVisitedLeaves;

        return result;
    }
}
