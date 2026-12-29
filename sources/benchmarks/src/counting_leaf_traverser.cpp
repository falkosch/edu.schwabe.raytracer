#include "counting_leaf_traverser.h"

namespace benchmarks
{
    CountingLeafTraverser::CountingLeafTraverser(const Mesh& mesh, const bool wholeLine) noexcept
        : mesh(mesh), wholeLine(wholeLine)
    {
    }

    Float CountingLeafTraverser::findNearestIntersection(
        const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* originIntersection,
        FacetIntersection& intersectionOut
    ) const noexcept
    {
        ++leafVisits;
        facetsInVisitedLeaves += geometryNodes.size();
        return mesh.findNearestIntersection(geometryNodes, rayCast, originIntersection, intersectionOut);
    }

    Float CountingLeafTraverser::findAnyIntersection(
        const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* originIntersection,
        FacetIntersection& intersectionOut
    ) const noexcept
    {
        ++leafVisits;
        facetsInVisitedLeaves += geometryNodes.size();
        if (wholeLine)
        {
            return rayCast.maxDistance;
        }
        return mesh.findAnyIntersection(geometryNodes, rayCast, originIntersection, intersectionOut);
    }
}
