#pragma once

#include "../meshes/Mesh.h"
#include "CSGLayer.h"
#include "CSGNode.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A closed mesh without solids that are cut out of it: a landscape with cellars, tunnels and building pits. As a
    // CSG form it is the difference of the mesh and the union of the cuts, a layer of positives. But a ray doesn't
    // take all of the mesh's spans to find its hit: the mesh is large, the cuts are few and most rays pass them by, so
    // it looks for the mesh's nearest hit alone, and where that lies in a cut for the next one beyond the cut. Where a
    // cut ends within the mesh, which shows by the way the ray crosses the mesh next, its wall is the hit.
    // The mesh's facets keep their materials (Mesh::getMaterials), which its hits name as the mesh's own; the cuts'
    // operands name theirs beyond them (CSGLayerOperand::setMaterial). The mesh's images (cutouts, normal maps) don't
    // count.
    class CutMesh final : public CSGNode
    {
    public:
        // The mesh's nearest hit takes this many times its cycles where a ray meets a cut: once more beyond it
        static constexpr auto LooksPerCut = static_cast<Float>(1.5);

        // The mesh is borrowed and outlives it; the cuts are positives all
        CutMesh(const Mesh* mesh, std::unique_ptr<const CSGLayer> cuts) noexcept;

        [[nodiscard]] const Mesh& getMesh() const noexcept;

        // The union of the cuts
        [[nodiscard]] const CSGLayer& getCuts() const noexcept;

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        // The mesh's on its facets
        [[nodiscard]] bool
        smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
        const Mesh* mesh;
        const CSGLayer* cuts;

        // What a ray hits: a facet of the mesh, or the wall of a cut
        struct Hit
        {
            // the ray it was found on: the given one, or for a ray through many cuts one that starts farther along it
            RayCast cast;
            Float offset;
            // along that one
            Float distance;
            // the wall, where it is one
            bool isWall;
            SpanBound wall;
        };

        // The nearest hit where the ray meets the cuts; facetOut takes the mesh's. Returns whether there is one
        [[nodiscard]] bool findHit(
            const RayCast& rayCast, const FacetIntersection* originIntersection, Hit& hitOut,
            FacetIntersection& facetOut
        ) const noexcept;
    };
}
