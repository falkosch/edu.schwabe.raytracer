#pragma once

#include <raytracing/geometry/FacetIntersection.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/partitioning/GeometryNodesTraverser.h>

namespace benchmarks
{
    using namespace vectorization;
    using namespace primitives;
    using namespace raytracer;

    // Counts what the leaf loops get to see, then forwards to the mesh's own leaf intersection, or for the spans, which
    // look into every leaf along the line, reports no hit (any-hit queries then go through all of them). Only used in
    // the untimed counting pass, so the timed path stays the production one.
    class CountingLeafTraverser final : public GeometryNodesTraverser<FacetIntersection>
    {
    public:
        CountingLeafTraverser(const Mesh& mesh, bool wholeLine) noexcept;

        [[nodiscard]] Float findNearestIntersection(
            GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* originIntersection,
            FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* originIntersection,
            FacetIntersection& intersectionOut
        ) const noexcept override;

        mutable ASizeT leafVisits{};
        mutable ASizeT facetsInVisitedLeaves{};

    private:
        const Mesh& mesh;
        bool wholeLine;
    };
}
