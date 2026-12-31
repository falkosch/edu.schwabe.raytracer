#include "raytracing/geometry/forms/csg/CutMesh.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/csg/merge_spans.h"
#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"

#include <cmath>

namespace raytracer
{
    namespace
    {
        // How often it looks on: beyond a cut, or behind a face that the ray's culling doesn't see, before it gives up
        constexpr auto MaxLooks = 256;

        // The ray from the distance along it on
        [[nodiscard]] RayCast beyond(const RayCast& rayCast, const Float distance) noexcept
        {
            return RayCast(
                Ray(point(rayCast.ray, distance), rayCast.ray.direction), rayCast.cullingMask, Zero<Size2>(),
                rayCast.maxDistance - distance
            );
        }

        // The mesh's next crossing with a ray
        struct Crossing
        {
            // infinite: none
            Float distance;
            // whether the ray leaves the mesh there: until then it is inside
            bool leaves;
        };

        // The mesh's first crossing beyond the distance along the ray, whichever way it goes. origin: the hit the ray
        // starts from there, or null
        [[nodiscard]] Crossing crossingBeyond(
            const Mesh& mesh, const RayCast& rayCast, const Float distance, const FacetIntersection* const origin,
            FacetIntersection& facetOut
        ) noexcept
        {
            constexpr auto Unlimited = std::numeric_limits<Float>::max();
            auto cast = RayCast(
                rayCast.ray, Zero<Float4::VectorBoolType>(), origin ? rayCast.originIds : Zero<Size2>(), Unlimited
            );
            if (distance > Zero<Float>())
            {
                cast.ray = Ray(point(rayCast.ray, distance), rayCast.ray.direction);
            }
            const auto found = mesh.findNearestIntersection(cast, origin, facetOut);
            if (!(found < Unlimited))
            {
                return {Infinity<Float>(), false};
            }
            return {distance + found, dot3(facetOut.msSurfaceNormal, rayCast.ray.direction) > Zero<Float>()};
        }

        // Whether the ray is inside the mesh at the distance along it, by its spans, which count an edge once that two
        // facets share: a hit may slip through between them
        [[nodiscard]] bool insideAt(const Mesh& mesh, const RayCast& rayCast, const Float distance) noexcept
        {
            SpanList spans;
            mesh.findSpans(
                RayCast(
                    Ray(point(rayCast.ray, distance), rayCast.ray.direction), Zero<Float4::VectorBoolType>(),
                    Zero<Size2>(), std::numeric_limits<Float>::max()
                ),
                spans
            );
            return spans.count > Zero<ASizeT>() && !(spans.begin()->entry.distance > Zero<Float>());
        }
    }

    CutMesh::CutMesh(const Mesh* const meshIn, std::unique_ptr<const CSGLayer> cutsIn) noexcept
        : CSGNode(
              CSGOperation::Difference, CSGOperand(static_cast<const Form*>(meshIn)),
              CSGOperand(std::unique_ptr<const Form>(std::move(cutsIn)))
          ),
          mesh(meshIn), cuts(static_cast<const CSGLayer*>(&getSecond().getForm()))
    {
    }

    const Mesh& CutMesh::getMesh() const noexcept
    {
        return *mesh;
    }

    const CSGLayer& CutMesh::getCuts() const noexcept
    {
        return *cuts;
    }

    bool CutMesh::findHit(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, Hit& hitOut,
        FacetIntersection& facetOut
    ) const noexcept
    {
        const auto frontFacesCulled = frontfaceCulled(rayCast);
        const auto backFacesCulled = backfaceCulled(rayCast);
        hitOut.cast = rayCast;
        hitOut.offset = Zero<Float>();
        SpanList spans;
        cuts->findSpans(hitOut.cast, spans);
        auto next = Zero<ASizeT>();
        const auto* origin = originIntersection;
        // the facet that a ray goes on behind
        FacetIntersection passed;
        auto crossing = crossingBeyond(*mesh, hitOut.cast, Zero<Float>(), origin, facetOut);
        for (auto look = 0; look < MaxLooks; ++look)
        {
            const auto& cast = hitOut.cast;
            const auto* const cut = next < spans.count ? spans.begin() + next : nullptr;
            // (where the cut begins at the ground, a box flush with a clearing, there is no ground between them)
            const auto until = cut ? cut->entry.distance - sameCrossing(max(cut->entry.distance, Zero<Float>()))
                                   : spans.knownUntil;
            if (crossing.distance < until)
            {
                if (outOfReach(cast, crossing.distance))
                {
                    return false;
                }
                if (!(crossing.leaves ? backFacesCulled : frontFacesCulled))
                {
                    hitOut.distance = crossing.distance;
                    hitOut.isWall = false;
                    return true;
                }
                passed = facetOut;
                crossing = crossingBeyond(*mesh, cast, crossing.distance, &passed, facetOut);
                continue;
            }
            // the ray comes to the cut through the mesh
            if (cut && crossing.leaves && !backFacesCulled && !cut->entry.cutOut
                && cut->entry.distance > Zero<Float>())
            {
                hitOut.distance = cut->entry.distance;
                hitOut.isWall = true;
                hitOut.wall = cut->entry;
                return !outOfReach(cast, hitOut.distance);
            }
            const auto end = cut ? cut->exit.distance : spans.knownUntil;
            if (outOfReach(cast, end) || !(end < Infinity<Float>()))
            {
                return false;
            }
            if (end >= spans.knownUntil)
            {
                // more cuts than the list holds: on from just before where it ends, as a ray of its own
                const auto from = beforeCrossing(spans.knownUntil);
                hitOut.offset += from;
                hitOut.cast = beyond(cast, from);
                spans = SpanList();
                cuts->findSpans(hitOut.cast, spans);
                next = Zero<ASizeT>();
                crossing = crossingBeyond(*mesh, hitOut.cast, Zero<Float>(), nullptr, facetOut);
                continue;
            }
            // (one that ends at the ground is open there)
            if (const auto behind = end + sameCrossing(end); crossing.distance < behind)
            {
                const auto entered = !crossing.leaves;
                crossing = crossingBeyond(*mesh, cast, behind, nullptr, facetOut);
                // it entered the mesh within the cut and never leaves it: it did so within the cut, or slips through
                // between two facets below it
                if (entered && !(crossing.distance < Infinity<Float>()))
                {
                    crossing.leaves = insideAt(*mesh, cast, behind);
                }
            }
            if (crossing.leaves && !frontFacesCulled && !cut->exit.cutOut)
            {
                hitOut.distance = end;
                hitOut.isWall = true;
                hitOut.wall = cut->exit;
                return true;
            }
            ++next;
        }
        return false;
    }

    bool CutMesh::smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept
    {
        return hit.node && dynamic_cast<const MeshGeometryNode*>(hit.node) && mesh->smoothPointAt(hit, pointOut);
    }

    SurfaceDifferentials CutMesh::differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept
    {
        // (a cut that is a mesh names the layer)
        if (!hit.node || dynamic_cast<const MeshGeometryNode*>(hit.node))
        {
            return mesh->differentialsAt(rayCast, hit);
        }
        // a cut's wall: the bound of a cut there, by a ray that starts just before it
        const auto& direction = rayCast.ray.direction;
        const auto distance = dot3(hit.msVertex - rayCast.ray.origin, direction) / dot3(direction, direction);
        const auto from = beforeCrossing(max(distance, Zero<Float>()));
        const auto cast = beyond(rayCast, from);
        SpanList spans;
        cuts->findSpans(cast, spans);
        const SpanBound* wall = nullptr;
        auto nearest = Infinity<Float>();
        for (const auto& span : spans)
        {
            for (const auto* const bound : {&span.entry, &span.exit})
            {
                if (const auto apart = std::abs(from + bound->distance - distance);
                    apart < nearest && bound->distance < spans.knownUntil)
                {
                    nearest = apart;
                    wall = bound;
                }
            }
        }
        if (!wall)
        {
            return {};
        }
        Float4 normal;
        auto differentials = cuts->spanDifferentials(cast, *wall, normal);
        // seen from inside the cut, its surface curves the other way
        differentials.curvature = wall->flipped ? differentials.curvature : -differentials.curvature;
        return differentials;
    }

    Float CutMesh::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        if (!primitives::overlaps(rayCast, cuts->getBounding()))
        {
            return mesh->findNearestIntersection(rayCast, originIntersection, intersectionOut);
        }
        Hit hit;
        // (what a mesh without materials leaves as it is)
        auto facet = intersectionOut;
        if (!findHit(rayCast, originIntersection, hit, facet))
        {
            return rayCast.maxDistance;
        }
        if (hit.isWall)
        {
            cuts->spanIntersection(hit.cast, hit.wall, intersectionOut);
            // the mesh begins where the cut ends
            if (!hit.wall.flipped)
            {
                intersectionOut.msSurfaceNormal = -intersectionOut.msSurfaceNormal;
                intersectionOut.surfaceNormal = -intersectionOut.surfaceNormal;
                intersectionOut.smoothedNormal = -intersectionOut.smoothedNormal;
            }
        }
        else
        {
            intersectionOut = facet;
        }
        return hit.offset + hit.distance;
    }

    Float CutMesh::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return primitives::overlaps(rayCast, cuts->getBounding())
                   ? findNearestIntersection(rayCast, originIntersection, intersectionOut)
                   : mesh->findAnyIntersection(rayCast, originIntersection, intersectionOut);
    }

    Float CutMesh::getIndividualIntersectionCosts() const noexcept
    {
        const auto area = surfaceArea(getBounding());
        const auto& bounds = cuts->getBounding();
        const auto low = max(bounds.minimum, getBounding().minimum);
        const auto high = min(bounds.maximum, getBounding().maximum);
        const auto share = area > Zero<Float>() && !anyTrue(high < low)
                               ? min(surfaceArea(AxisAlignedBoundingBox(low, high)) / area, One<Float>())
                               : Zero<Float>();
        return mesh->getIndividualIntersectionCosts() * (One<Float>() + share * LooksPerCut)
            + share * cuts->getSpanCosts();
    }
}
