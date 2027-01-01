#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"
#include "raytracing/geometry/forms/meshes/add_covered_parts.h"
#include "raytracing/geometry/forms/meshes/compute_tangents.h"
#include "raytracing/geometry/forms/meshes/facets.h"
#include "raytracing/geometry/forms/meshes/gltf/load_gltf.h"
#include "raytracing/geometry/forms/meshes/parse_mtl.h"
#include "raytracing/geometry/forms/meshes/parse_obj.h"
#include "raytracing/geometry/forms/meshes/parse_off.h"
#include "raytracing/geometry/forms/meshes/textureCoordinates.h"
#include "raytracing/geometry/forms/meshes/vertices.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <fstream>
#include <functional>
#include <ios>
#include <limits>
#include <logging.h>
#include <string>
#include <unordered_map>

static const auto Log = logging::scope("Mesh");

namespace raytracer
{
    Mesh::Mesh() noexcept = default;

    Mesh::Mesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    ) noexcept
        : traverser(std::move(traverser)), balancer(std::move(balancer))
    {
    }

    Mesh::~Mesh()
    {
        clear();
    }

    AxisAlignedBoundingBox Mesh::getBounding() const noexcept
    {
        return bounding;
    }

    ASizeT Mesh::getFaceCount() const noexcept
    {
        return facetIndices.size();
    }

    bool Mesh::isSolid() const noexcept
    {
        return closed;
    }

    bool Mesh::isClosed() const noexcept
    {
        return closed;
    }

    bool Mesh::isTwoSided() const noexcept
    {
        return !closed && !partOfSolid;
    }

    Float Mesh::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        // a mesh without a traverser tests every facet, also when setTreeBalancer gave it a KD-tree
        if (graph && traverser)
        {
            return traverser->findNearestIntersection(*this, *graph, rayCast, originIntersection, intersectionOut);
        }
        assert(nodes.size() == facetNodes.size());
        return findNearestIntersection(nodes, rayCast, originIntersection, intersectionOut);
    }

    Float Mesh::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        // a mesh without a traverser tests every facet, also when setTreeBalancer gave it a KD-tree
        if (graph && traverser)
        {
            return traverser->findAnyIntersection(*this, *graph, rayCast, originIntersection, intersectionOut);
        }
        assert(nodes.size() == facetNodes.size());
        return findAnyIntersection(nodes, rayCast, originIntersection, intersectionOut);
    }

    namespace
    {
        constexpr auto NoLeafOffset = std::numeric_limits<ASizeT>::max();
        constexpr auto NoEntry = std::numeric_limits<ASizeT>::max();
        constexpr ASizeT BlockWidth{FacetLanes::SIZE};

        // Offset of geometryNodes in graph->leafGeometry, or NoLeafOffset if the span lies elsewhere (e.g. the node
        // list of a mesh without KD-tree).
        [[nodiscard]] ASizeT leafOffsetOf(const KDTreeRoot* const graph, const GeometryNodeSpan geometryNodes) noexcept
        {
            if (!graph)
            {
                return NoLeafOffset;
            }
            const auto* const begin = graph->leafGeometry.data();
            const auto* const end = begin + graph->leafGeometry.size();
            constexpr auto less = std::less<GeometryNode* const*>();
            if (less(geometryNodes.data(), begin) || less(end, geometryNodes.data() + geometryNodes.size()))
            {
                return NoLeafOffset;
            }
            return static_cast<ASizeT>(geometryNodes.data() - begin);
        }

        // the components of a block's vectors, vector i in lane i
        [[nodiscard]] std::array<FacetLanes, 4> toLanes(const std::array<Float4, BlockWidth>& vectors) noexcept
        {
            const auto lower = Float4x4(vectors.data());
            const auto upper = Float4x4(vectors.data() + Float4x4::SIZE_SOA);
            return {
                FacetLanes{lower.soaX, upper.soaX}, FacetLanes{lower.soaY, upper.soaY},
                FacetLanes{lower.soaZ, upper.soaZ},
                FacetLanes{lower.soaW, upper.soaW}
            };
        }

        // Entry of the origin's facet in the leaf starting at offset, or NoEntry.
        [[nodiscard]] ASizeT originEntryOf(
            const GeometryNodeSpan geometryNodes, const ASizeT offset, const FacetIntersection* const originIntersection
        ) noexcept
        {
            if (originIntersection)
            {
                for (auto i = ASizeT{0}; i < geometryNodes.size(); ++i)
                {
                    if (originIntersection->node == geometryNodes[i])
                    {
                        return offset + i;
                    }
                }
            }
            return NoEntry;
        }

        // planeNormals.v0 is the facet's unnormalized flat normal, so its determinant has the flat normal's sign
        [[nodiscard]] bool culled(const FacetNormals& planeNormals, const RayCast& rayCast) noexcept
        {
            const auto frontfaced = isNegative(dot3v(planeNormals.v0, rayCast.ray.direction));
            const auto culledBack = !frontfaced & backfaceCulled(rayCast);
            const auto culledFront = !!frontfaced & frontfaceCulled(rayCast);
            return static_cast<bool>(culledBack | culledFront);
        }

        // bit i set where entry first + i lies in [begin, end) and isn't the origin's entry
        [[nodiscard]] unsigned
        candidateLanes(const ASizeT first, const ASizeT begin, const ASizeT end, const ASizeT originEntry) noexcept
        {
            const auto low = begin > first ? begin - first : ASizeT{0};
            const auto high = std::min(end - first, BlockWidth);
            const auto lanes = ((1u << high) - 1u) & ~((1u << low) - 1u);
            // the origin's lane bit, or 0 if the origin isn't in this block (no branch)
            const auto originLane = originEntry - first;
            const auto originBit = static_cast<unsigned>(originLane < BlockWidth) << (originLane & (BlockWidth - 1));
            return lanes & ~originBit;
        }

        // A hit that counts wherever it lies on its facet: what the loops below ask of a mesh without cutouts
        struct EveryHit
        {
            template <typename... Hit>
            [[nodiscard]] constexpr bool operator()(const Hit&...) const noexcept
            {
                return true;
            }
        };

        // Nearest hit among the entries [begin, end): returns { u, v, distance } and sets nearestEntry, or returns
        // maxDistance. Hits are taken in entry order against the nearest hit so far, as in the single-facet loop.
        // counts(entry, test, lane) tells whether a hit is one (a mesh's cutouts: asked only of the hits nearer than
        // the nearest so far).
        template <typename Counts>
        Float4 nearestHitInBlocks(
            const std::vector<FacetNormalsBlock>& blocks, const ASizeT begin, const ASizeT end,
            const ASizeT originEntry,
            const RayCast& rayCast, ASizeT& nearestEntry, const Counts& counts
        ) noexcept
        {
            const auto ray = FacetBlockRay(rayCast.ray);
            const auto cullBack = backfaceCulled(rayCast);
            const auto cullFront = frontfaceCulled(rayCast);

            auto nearestTexCoordsAndDistance = Float4{rayCast.maxDistance};
            for (auto first = begin / BlockWidth * BlockWidth; first < end; first += BlockWidth)
            {
                const auto test = intersectionsHavel(
                    blocks[first / BlockWidth], ray, FacetLanes{zzzz(nearestTexCoordsAndDistance)},
                    candidateLanes(first, begin, end, originEntry), cullBack, cullFront
                );
                if (test.hits == 0)
                {
                    continue;
                }
                // the distances of the block's lanes in one division; the nearest of the hit lanes, the first of equal
                // ones. Scalar over the hit bits, as a rule one: as a vector minimum (the other lanes infinitely far,
                // the lane by the mask of the equal ones) coherent rays took 190 cycles instead of 173 in the teapot,
                // 234 instead of 225 in the dragon (mesh_benchmarks.cpp)
                const auto distances = test.detT / test.determinant;
                auto nearestDistance = z(nearestTexCoordsAndDistance);
                auto nearestLane = -1;
                for (auto hits = test.hits; hits != 0; hits &= hits - 1)
                {
                    if (const auto lane = std::countr_zero(hits);
                        distances[lane] < nearestDistance
                        && counts(first + static_cast<ASizeT>(lane), test, lane))
                    {
                        nearestDistance = distances[lane];
                        nearestLane = lane;
                    }
                }
                // u and v of that lane only
                if (nearestLane >= 0)
                {
                    nearestTexCoordsAndDistance = texCoordsAndDistance(test, nearestLane);
                    nearestEntry = first + static_cast<ASizeT>(nearestLane);
                }
            }
            return nearestTexCoordsAndDistance;
        }

        // Like nearestHitInBlocks, but returns the first hit in entry order.
        template <typename Counts>
        Float4 anyHitInBlocks(
            const std::vector<FacetNormalsBlock>& blocks, const ASizeT begin, const ASizeT end,
            const ASizeT originEntry,
            const RayCast& rayCast, ASizeT& hitEntry, const Counts& counts
        ) noexcept
        {
            const auto ray = FacetBlockRay(rayCast.ray);
            const auto cullBack = backfaceCulled(rayCast);
            const auto cullFront = frontfaceCulled(rayCast);

            const auto maxDistance = FacetLanes{rayCast.maxDistance};
            for (auto first = begin / BlockWidth * BlockWidth; first < end; first += BlockWidth)
            {
                const auto test = intersectionsHavel(
                    blocks[first / BlockWidth], ray, maxDistance, candidateLanes(first, begin, end, originEntry),
                    cullBack,
                    cullFront
                );
                if (test.hits == 0)
                {
                    continue;
                }
                // the distances of the block's lanes in one division: the first hit lane whose distance in t is nearer
                // than the distance in preserved d; u and v of that lane only
                for (auto nearer = static_cast<unsigned>(isNegative(test.detT / test.determinant < maxDistance)) &
                         test.hits; nearer != 0; nearer &= nearer - 1)
                {
                    const auto lane = std::countr_zero(nearer);
                    if (counts(first + static_cast<ASizeT>(lane), test, lane))
                    {
                        hitEntry = first + static_cast<ASizeT>(lane);
                        return texCoordsAndDistance(test, lane);
                    }
                }
            }
            return Float4(rayCast.maxDistance);
        }

        // The single-facet loop over a node list that isn't a leaf of the KD-tree; counts takes the facet's index.
        template <typename Counts>
        Float4 nearestHitInNodes(
            const GeometryNodeSpan geometryNodes, const RayCast& rayCast,
            const FacetIntersection* const originIntersection,
            const std::vector<FacetNormals>& planeNormals, ASizeT& nearestIndex, const Counts& counts
        ) noexcept
        {
            // a mesh that keeps its planes in its leaves' blocks alone computes them anew here
            const auto stored = !planeNormals.empty();
            FacetNormals computed;
            auto nearestTexCoordsAndDistance = Float4{rayCast.maxDistance};
            for (const auto node : geometryNodes)
            {
                // avoid self-occlusion
                if (originIntersection && originIntersection->node == node)
                {
                    continue;
                }

                // the mesh's own nodes: a checked cast here took as long as the facet's test (38 against 20 cycles)
                assert(dynamic_cast<const MeshGeometryNode*>(node));
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
                const auto* const facetNode = static_cast<const MeshGeometryNode*>(node);
                const auto index = facetNode->index();
                const auto& planes = stored ? planeNormals[index] : (computed = facetPlanes(facetNode->corners()));
                if (culled(planes, rayCast))
                {
                    continue;
                }

                const auto facetTexCoordsAndDistance =
                    nearestIntersectionHavel(planes, rayCast, zzzz(nearestTexCoordsAndDistance));
                if (z(facetTexCoordsAndDistance < nearestTexCoordsAndDistance)
                    && counts(index, facetTexCoordsAndDistance))
                {
                    nearestTexCoordsAndDistance = facetTexCoordsAndDistance;
                    nearestIndex = index;
                }
            }
            return nearestTexCoordsAndDistance;
        }

        // Like nearestHitInNodes, but stops at the first hit.
        template <typename Counts>
        Float4 anyHitInNodes(
            const GeometryNodeSpan geometryNodes, const RayCast& rayCast,
            const FacetIntersection* const originIntersection,
            const std::vector<FacetNormals>& planeNormals, ASizeT& hitIndex, const Counts& counts
        ) noexcept
        {
            // a mesh that keeps its planes in its leaves' blocks alone computes them anew here
            const auto stored = !planeNormals.empty();
            FacetNormals computed;
            const auto maxDistance = Float4(rayCast.maxDistance);
            for (const auto node : geometryNodes)
            {
                // avoid self-occlusion
                if (originIntersection && originIntersection->node == node)
                {
                    continue;
                }

                // the mesh's own nodes: a checked cast here took as long as the facet's test (38 against 20 cycles)
                assert(dynamic_cast<const MeshGeometryNode*>(node));
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
                const auto* const facetNode = static_cast<const MeshGeometryNode*>(node);
                const auto index = facetNode->index();
                const auto& planes = stored ? planeNormals[index] : (computed = facetPlanes(facetNode->corners()));
                if (culled(planes, rayCast))
                {
                    continue;
                }

                const auto facetTexCoordsAndDistance =
                    nearestIntersectionHavel(planes, rayCast, zzzz(maxDistance));

                // check whether the distance in t is nearer than the distance in preserved d
                if (z(facetTexCoordsAndDistance < maxDistance) && counts(index, facetTexCoordsAndDistance))
                {
                    hitIndex = index;
                    return facetTexCoordsAndDistance;
                }
            }
            return maxDistance;
        }
    }

    Float Mesh::findNearestIntersection(
        const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* const originIntersection,
        FacetIntersection& intersectionOut
    ) const noexcept
    {
        if (outOfReach(rayCast, Zero<Float>()))
        {
            return rayCast.maxDistance;
        }

        if (const auto offset = leafOffsetOf(graph.get(), geometryNodes); offset != NoLeafOffset)
        {
            auto nearestEntry = NoEntry;
            const auto originEntry = originEntryOf(geometryNodes, offset, originIntersection);
            // a branch per leaf: few meshes have cutouts, and theirs ask the masks hit by hit
            const auto nearestTexCoordsAndDistance =
                cutouts.empty()
                    ? nearestHitInBlocks(
                          leafPlaneNormalBlocks, offset, offset + geometryNodes.size(), originEntry, rayCast,
                          nearestEntry, EveryHit{}
                      )
                    : nearestHitInBlocks(
                          leafPlaneNormalBlocks, offset, offset + geometryNodes.size(), originEntry, rayCast,
                          nearestEntry, [this, &rayCast](const ASizeT entry, const auto& test, const int lane)
                          {
                              return coverageAt(facetOfEntry(entry), texCoordsAndDistance(test, lane), rayCast)
                                  >= MinCoverage;
                          }
                      );
            return nearestEntry != NoEntry
                       ? hitInLeaf(nearestEntry, nearestTexCoordsAndDistance, rayCast, intersectionOut)
                       : rayCast.maxDistance;
        }
        auto nearestIndex = NoEntry;
        const auto nearestTexCoordsAndDistance =
            cutouts.empty()
                ? nearestHitInNodes(geometryNodes, rayCast, originIntersection, planeNormals, nearestIndex, EveryHit{})
                : nearestHitInNodes(
                      geometryNodes, rayCast, originIntersection, planeNormals, nearestIndex,
                      [this, &rayCast](const ASizeT facet, const Float4& hit)
                      {
                          return coverageAt(facet, hit, rayCast) >= MinCoverage;
                      }
                  );
        return nearestIndex != NoEntry
                   ? hitOnFacet(nearestIndex, nearestTexCoordsAndDistance, rayCast, intersectionOut)
                   : rayCast.maxDistance;
    }

    // Finds any intersection of a Ray within a geometry.
    Float Mesh::findAnyIntersection(
        const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* const originIntersection,
        FacetIntersection& intersectionOut
    ) const noexcept
    {
        if (outOfReach(rayCast, Zero<Float>()))
        {
            return rayCast.maxDistance;
        }

        if (const auto offset = leafOffsetOf(graph.get(), geometryNodes); offset != NoLeafOffset)
        {
            auto hitEntry = NoEntry;
            const auto originEntry = originEntryOf(geometryNodes, offset, originIntersection);
            const auto hitTexCoordsAndDistance =
                cutouts.empty()
                    ? anyHitInBlocks(
                          leafPlaneNormalBlocks, offset, offset + geometryNodes.size(), originEntry, rayCast,
                          hitEntry, EveryHit{}
                      )
                    : anyHitInBlocks(
                          leafPlaneNormalBlocks, offset, offset + geometryNodes.size(), originEntry, rayCast,
                          hitEntry, [this, &rayCast](const ASizeT entry, const auto& test, const int lane)
                          {
                              return coverageAt(facetOfEntry(entry), texCoordsAndDistance(test, lane), rayCast)
                                  >= MinCoverage;
                          }
                      );
            return hitEntry != NoEntry
                       ? hitInLeaf(hitEntry, hitTexCoordsAndDistance, rayCast, intersectionOut, false)
                       : rayCast.maxDistance;
        }
        auto hitIndex = NoEntry;
        const auto hitTexCoordsAndDistance =
            cutouts.empty()
                ? anyHitInNodes(geometryNodes, rayCast, originIntersection, planeNormals, hitIndex, EveryHit{})
                : anyHitInNodes(
                      geometryNodes, rayCast, originIntersection, planeNormals, hitIndex,
                      [this, &rayCast](const ASizeT facet, const Float4& hit)
                      {
                          return coverageAt(facet, hit, rayCast) >= MinCoverage;
                      }
                  );
        return hitIndex != NoEntry
                   ? hitOnFacet(hitIndex, hitTexCoordsAndDistance, rayCast, intersectionOut, false)
                   : rayCast.maxDistance;
    }

    Float Mesh::hitInLeaf(
        const ASizeT entry, const Float4& uvAndDistance, const RayCast& rayCast, FacetIntersection& intersectionOut,
        const bool bent
    ) const noexcept
    {
        if (anyTrue(outOfReach(rayCast, zzzz(uvAndDistance))))
        {
            return rayCast.maxDistance;
        }
        // The facet's first plane from its lane of the block, which the leaf's loop has just read: three values of
        // three lane vectors, one by one (there is no vector they are lanes of)
        const auto& plane = leafPlaneNormalBlocks[entry / BlockWidth].v0;
        const auto lane = entry % BlockWidth;
        intersectionAt(
            facetOfEntry(entry), Float4(plane[0][lane], plane[1][lane], plane[2][lane], Zero<Float>()),
            uvAndDistance, rayCast, intersectionOut, bent
        );
        return z(uvAndDistance);
    }

    Float Mesh::hitOnFacet(
        const ASizeT facet, const Float4& uvAndDistance, const RayCast& rayCast, FacetIntersection& intersectionOut,
        const bool bent
    ) const noexcept
    {
        if (anyTrue(outOfReach(rayCast, zzzz(uvAndDistance))))
        {
            return rayCast.maxDistance;
        }
        intersectionAt(
            facet, zeroW(planeNormals.empty() ? facetPlanes(corners(facet)).v0 : planeNormals[facet].v0),
            uvAndDistance, rayCast, intersectionOut, bent
        );
        return z(uvAndDistance);
    }

    namespace
    {
        // The texture coordinates at { u, v } of a facet's corners, as facetIntersectionAt takes them: u in the w of
        // the normals' lanes
        [[nodiscard]] Float4 texCoordsAt(const FacetSurface& surface, const Float4& u, const Float4& v) noexcept
        {
            const auto normalAndU = multiplyAdd(v, surface.toThird, multiplyAdd(u, surface.toSecond, surface.first));
            const auto& vs = surface.vAndNormalLength;
            const auto vAt = multiplyAdd(v, zzzz(vs), multiplyAdd(u, yyyy(vs), xxxx(vs)));
            return blend<true, false, false, false>(vAt, wwww(normalAndU));
        }
    }

    void Mesh::intersectionAt(
        const ASizeT facet, const Float4& planeNormal, const Float4& uvAndDistance, const RayCast& rayCast,
        FacetIntersection& intersectionOut, const bool bent
    ) const noexcept
    {
        // the facet's node without a look into the list of them
        facetIntersectionAt(surfaces[facet], planeNormal, uvAndDistance, rayCast, &facetNodes[facet], intersectionOut);
        // a file's facets name their materials
        if (!facetMaterials.empty())
        {
            intersectionOut.material = facetMaterials[facet];
            // a branch: few meshes have cutouts, and few rays a width
            if (!cutouts.empty() && hasWidth(rayCast))
            {
                intersectionOut.coverage = coverageAt(facet, uvAndDistance, rayCast);
            }
            // a branch: few meshes have normal maps. Not for an any hit: a shadow ray's occluder is asked for no
            // normal, or as glass for its facet's smooth one (the Interior scene took 3.9 % more CPU time with the
            // bend at every hit, paired runs)
            if (bent && !normalMaps.empty())
            {
                bendNormal(facet, uvAndDistance, intersectionOut);
            }
        }
    }

    Float Mesh::coverageAt(
        const ASizeT facet, const Float4& uvAndDistance, const RayCast& rayCast
    ) const noexcept
    {
        const auto* const mask = cutouts[facetMaterials[facet]].get();
        if (!mask)
        {
            return One<Float>();
        }
        const auto& surface = surfaces[facet];
        const auto texCoords = texCoordsAt(surface, xxxx(uvAndDistance), yyyy(uvAndDistance));
        if (!hasWidth(rayCast))
        {
            return mask->covers(texCoords) ? One<Float>() : Zero<Float>();
        }
        // The width of the ray's footprint in texture coordinates, the geometric mean of the ellipse's two: its area
        // on the facet grows by the cosine, and the facet's area there per its own is the determinant of its corners'
        // differences per the length of its plane's normal. Half of that width, as the normal maps take: the levels'
        // texels reach over more than a square, beyond the card's border too, where no facet is, and by all of it far
        // leaves got too light (a full render's error at 28 m 4.5 of 255 for 3.8 without, by half of it 3.6)
        constexpr auto LeastCosine = static_cast<Float>(0.05);
        const auto normal = multiplyAdd(
            yyyy(uvAndDistance), surface.toThird, multiplyAdd(xxxx(uvAndDistance), surface.toSecond, surface.first)
        );
        const auto cosine = max(vectorization::abs(dot3(normal, rayCast.ray.direction)), LeastCosine);
        const auto& vs = surface.vAndNormalLength;
        const auto determinant = w(surface.toSecond) * z(vs) - w(surface.toThird) * y(vs);
        const auto perLength = vectorization::sqrt(vectorization::abs(determinant) / (w(vs) * cosine));
        const auto covered = mask->coverage(texCoords, Half<Float>() * widthAt(rayCast, z(uvAndDistance)) * perLength);
        // what is left of a ray counts as little as what is covered: a mask that is there all around the ray is so
        // within rounding
        return covered > One<Float>() - MinCoverage ? One<Float>() : covered;
    }

    void Mesh::bendNormal(
        const ASizeT facet, const Float4& uvAndDistance, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto* const map = normalMaps[intersectionOut.material].get();
        if (!map)
        {
            return;
        }
        const auto bent = bentNormal(
            facet, xxxx(uvAndDistance), yyyy(uvAndDistance), map->sample(intersectionOut.texCoords),
            intersectionOut.surfaceNormal
        );
        // the smooth normal's w as it was
        intersectionOut.smoothedNormal = blend<false, false, false, true>(bent, intersectionOut.smoothedNormal);
    }

    Float4 Mesh::bentNormal(
        const ASizeT facet, const Float4& u, const Float4& v, const Float4& mapped, const Float4& flatNormal
    ) const noexcept
    {
        const auto& surface = surfaces[facet];
        // the corners' normals between them, not normalized, as the bakers take them (u in w)
        const auto normal = zeroW(multiplyAdd(v, surface.toThird, multiplyAdd(u, surface.toSecond, surface.first)));
        return NormalMap::bend(mapped, normal, flatNormal, tangents[facet].at(u, v));
    }

    bool Mesh::hasImageMaps() const noexcept
    {
        return !cutouts.empty() || !normalMaps.empty();
    }

    namespace
    {
        // The barycentric coordinates u and v (in every lane) of a point on a facet, by the facet's edges from its
        // first corner, their cross product and the way from there to the point
        [[nodiscard]] std::pair<Float4, Float4> coordinatesOn(
            const Float4& edge1, const Float4& edge2, const Float4& planeNormal, const Float4& toPoint
        ) noexcept
        {
            const auto squaredLength =
                max(dot3v(planeNormal, planeNormal), Float4(std::numeric_limits<Float>::min()));
            return {
                dot3v(cross3(toPoint, edge2), planeNormal) / squaredLength,
                dot3v(cross3(edge1, toPoint), planeNormal) / squaredLength
            };
        }
    }

    bool Mesh::smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept
    {
        if (!hit.node)
        {
            return false;
        }
        const auto facet = static_cast<const MeshGeometryNode*>(hit.node)->index();
        const auto& surface = surfaces[facet];
        // a branch: a facet with one normal is flat, and its corners needn't be fetched
        if (allTrue(zeroW(abs(surface.toSecond) + abs(surface.toThird)) == Zero<Float4>()))
        {
            return false;
        }
        const auto [first, second, third] = corners(facet);
        const auto edge1 = second - first;
        const auto edge2 = third - first;
        const auto planeNormal = cross3(edge1, edge2);
        const auto fromFirst = hit.msVertex - first;
        const auto [u, v] = coordinatesOn(edge1, edge2, planeNormal, fromFirst);

        // How far the point lies below the plane across each corner's normal, times its coordinate there. The mean of
        // its feet on these planes by the coordinates (Hanika 2021) lies twice as far off the facet as the surface
        // with those normals at the corners, on a sphere and wherever a quadric is as good as the surface: half of
        // that way
        const auto normal = zeroW(surface.first);
        const auto secondNormal = zeroW(surface.first + surface.toSecond);
        const auto thirdNormal = zeroW(surface.first + surface.toThird);
        const auto depth = [](const Float4& fromCorner, const Float4& across, const Float4& share)
        {
            return max(-dot3v(fromCorner, across), Zero<Float4>()) * share;
        };
        const auto firstDepth = depth(fromFirst, normal, One<Float4>() - u - v);
        const auto secondDepth = depth(hit.msVertex - second, secondNormal, u);
        const auto thirdDepth = depth(hit.msVertex - third, thirdNormal, v);
        // not where the surface is hollow or flat there, nor for the surface's other side
        if (!(allTrue(firstDepth + secondDepth + thirdDepth > Zero<Float4>())
            && allTrue(dot3v(hit.msSurfaceNormal, planeNormal) > Zero<Float4>())))
        {
            return false;
        }
        pointOut.msVertex = hit.msVertex
            + Half<Float4>() * (firstDepth * normal + secondDepth * secondNormal + thirdDepth * thirdNormal);
        pointOut.normal = normalize3(zeroW(multiplyAdd(v, surface.toThird, multiplyAdd(u, surface.toSecond, normal))));
        return true;
    }

    Float4 Mesh::filteredNormal(const FacetIntersection& hit, const Float4& footprint) const noexcept
    {
        const auto* const map = getNormalMap(hit.material);
        if (!map || !hit.node)
        {
            return Zero<Float4>();
        }
        // The hit's { u, v } on its facet from its point, for the texture coordinates and the smooth normal there: the
        // hit keeps the bent normal, and the coordinates by the object's texture transform
        const auto facet = static_cast<const MeshGeometryNode*>(hit.node)->index();
        const auto& surface = surfaces[facet];
        const auto facetCorners = corners(facet);
        const auto edge1 = facetCorners.v1 - facetCorners.v0;
        const auto edge2 = facetCorners.v2 - facetCorners.v0;
        const auto planeNormal = cross3(edge1, edge2);
        const auto [u, v] = coordinatesOn(edge1, edge2, planeNormal, hit.msVertex - facetCorners.v0);

        const auto mapped = map->sampleFiltered(texCoordsAt(surface, u, v), footprint);
        // a branch: near surfaces' footprints are few texels
        if (!(w(mapped) > Zero<Float>()))
        {
            return Zero<Float4>();
        }
        return oneW(bentNormal(facet, u, v, mapped, hit.msSurfaceNormal));
    }

    SurfaceDifferentials Mesh::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // the debug view of the tree's voxels hits none of its facets
        if (!hit.node)
        {
            return {};
        }
        const auto facet = static_cast<const MeshGeometryNode*>(hit.node)->index();
        const auto& surface = surfaces[facet];
        const auto facetCorners = corners(facet);
        const auto edge1 = facetCorners.v1 - facetCorners.v0;
        const auto edge2 = facetCorners.v2 - facetCorners.v0;

        // The gradients of the barycentric coordinates: each across the facet's edge along which it stays the same
        const auto planeNormal = cross3(edge1, edge2);
        const auto squaredLength = max(dot3v(planeNormal, planeNormal), Float4(std::numeric_limits<Float>::min()));
        const auto alongFirst = zeroW(cross3(edge2, planeNormal) / squaredLength);
        const auto alongSecond = zeroW(cross3(planeNormal, edge1) / squaredLength);

        // u and v grow with them by the corners' differences; the normal's divergence over the facet is twice the mean
        // curvature
        const auto& vs = surface.vAndNormalLength;
        return {
            multiplyAdd(alongSecond, wwww(surface.toThird), alongFirst * wwww(surface.toSecond)),
            multiplyAdd(alongSecond, zzzz(vs), alongFirst * yyyy(vs)),
            Half<Float>() * x(dot3v(alongFirst, surface.toSecond) + dot3v(alongSecond, surface.toThird))
        };
    }

    void Mesh::setCutout(const ASizeT material, std::shared_ptr<const CutoutMask> mask)
    {
        assert(material > 0 && material <= materials.size());
        if (cutouts.empty())
        {
            cutouts.resize(materials.size() + 1);
        }
        cutouts[material] = std::move(mask);
        if (std::ranges::none_of(cutouts, [](const auto& set) { return set != nullptr; }))
        {
            cutouts.clear();
        }
    }

    const CutoutMask* Mesh::getCutout(const ASizeT material) const noexcept
    {
        return material < cutouts.size() ? cutouts[material].get() : nullptr;
    }

    void Mesh::setNormalMap(const ASizeT material, std::shared_ptr<const NormalMap> map)
    {
        assert(material > 0 && material <= materials.size());
        if (normalMaps.empty())
        {
            normalMaps.resize(materials.size() + 1);
        }
        normalMaps[material] = std::move(map);
        if (std::ranges::none_of(normalMaps, [](const auto& set) { return set != nullptr; }))
        {
            normalMaps.clear();
        }
        else if (tangents.empty())
        {
            tangents = computeTangents(vertices, facetIndices, surfaces);
        }
    }

    const NormalMap* Mesh::getNormalMap(const ASizeT material) const noexcept
    {
        return material < normalMaps.size() ? normalMaps[material].get() : nullptr;
    }

    namespace
    {
        // Crossings this close count as one (an edge or vertex several facets share, whose distances differ in the last
        // bits by the facets' planes): a share of their distance or of the box's extent along the ray, the larger
        [[nodiscard]] Float crossingTolerance() noexcept
        {
            return static_cast<Float>(32) * Epsilon<Float>();
        }

        // The factor of eps that bounds the rounding of Havel's barycentric coordinates per the magnitudes they come
        // from: the point's coordinates come out of a cancellation of the origin's and the direction's (as large as
        // their lengths to the point), which the dot product with the facet's plane scales by its norm. Far from small
        // facets (a mesh of 10^5 facets seen from 8 times its size), the coordinates are off by 1e-5 and more: a ray
        // through an edge would pass between the two facets that share it, a fixed slack would let both find it.
        [[nodiscard]] Float coordinateRounding() noexcept
        {
            return static_cast<Float>(16) * Epsilon<Float>();
        }

        // A ray that starts somewhere on the mesh (not on a facet it knows) starts on the crossing nearest to its start
        // within this share of the box's extent along the ray, either way: its origin came through the transforms of
        // CSG operands, rounded.
        [[nodiscard]] Float looseTolerance() noexcept
        {
            return static_cast<Float>(1e-4);
        }

        // The ray in the frame of the watertight test (Woop et al. 2013): the axis of its largest component as z (kz),
        // the other two (kx, ky, swapped where it runs down z, so that the frame keeps its handedness) sheared so that
        // the ray runs along z
        struct WatertightRay
        {
            Float4 origin;
            std::array<ASizeT, 3> axes;
            Float shearX, shearY, shearZ;
        };

        [[nodiscard]] Float axisComponent(const Float4& v, const ASizeT axis) noexcept
        {
            return axis == Zero<ASizeT>() ? x(v) : axis == One<ASizeT>() ? y(v) : z(v);
        }

        [[nodiscard]] WatertightRay watertightRay(const Ray& ray) noexcept
        {
            const auto& direction = ray.direction;
            const auto magnitudes = abs(direction);
            const auto kz = x(magnitudes) >= y(magnitudes)
                                ? (x(magnitudes) >= z(magnitudes) ? Zero<ASizeT>() : Two<ASizeT>())
                                : (y(magnitudes) >= z(magnitudes) ? One<ASizeT>() : Two<ASizeT>());
            auto kx = (kz + One<ASizeT>()) % 3;
            auto ky = (kx + One<ASizeT>()) % 3;
            const auto along = axisComponent(direction, kz);
            if (along < Zero<Float>())
            {
                std::swap(kx, ky);
            }
            return WatertightRay{
                ray.origin, {kx, ky, kz}, axisComponent(direction, kx) / along, axisComponent(direction, ky) / along,
                One<Float>() / along
            };
        }

        // Whether the ray's line crosses the facet, by the watertight test: of two facets that share an edge exactly
        // one finds a line through it (both where it passes through the edge exactly, as the edge's function is then 0
        // in double precision too), whatever the rounding. Sets the distance and whether it enters (the facet faces the
        // ray). Scalar: it decides only the crossings near a facet's edges, where the facet block test's coordinates
        // are too coarse, about 1 in 100 of those found. On an edge: where it passes through one exactly, and the facet
        // beside it finds the same crossing.
        [[nodiscard]] bool watertightCrossing(
            const WatertightRay& ray, const Facet& facet, Float& distanceOut, bool& entryOut, bool& onEdgeOut
        ) noexcept
        {
            const auto [kx, ky, kz] = ray.axes;
            const auto a = facet.v0 - ray.origin;
            const auto b = facet.v1 - ray.origin;
            const auto c = facet.v2 - ray.origin;
            const auto az = axisComponent(a, kz);
            const auto bz = axisComponent(b, kz);
            const auto cz = axisComponent(c, kz);
            const auto ax = axisComponent(a, kx) - ray.shearX * az;
            const auto ay = axisComponent(a, ky) - ray.shearY * az;
            const auto bx = axisComponent(b, kx) - ray.shearX * bz;
            const auto by = axisComponent(b, ky) - ray.shearY * bz;
            const auto cx = axisComponent(c, kx) - ray.shearX * cz;
            const auto cy = axisComponent(c, ky) - ray.shearY * cz;
            // the edges' functions: each is the negated one of the facet beside it, also rounded (no FMA contraction)
            auto u = cx * by - cy * bx;
            auto v = ax * cy - ay * cx;
            auto w = bx * ay - by * ax;
            if (u == Zero<Float>() || v == Zero<Float>() || w == Zero<Float>())
            {
                const auto edge = [](const Float px, const Float py, const Float qx, const Float qy)
                {
                    return static_cast<Float>(
                        static_cast<Float_64>(px) * static_cast<Float_64>(qy)
                        - static_cast<Float_64>(py) * static_cast<Float_64>(qx)
                    );
                };
                u = edge(cx, cy, bx, by);
                v = edge(ax, ay, cx, cy);
                w = edge(bx, by, ax, ay);
            }
            if ((u < Zero<Float>() || v < Zero<Float>() || w < Zero<Float>())
                && (u > Zero<Float>() || v > Zero<Float>() || w > Zero<Float>()))
            {
                return false;
            }
            const auto determinant = u + v + w;
            if (determinant == Zero<Float>())
            {
                return false;
            }
            distanceOut = ray.shearZ * (u * az + v * bz + w * cz) / determinant;
            entryOut = determinant > Zero<Float>();
            onEdgeOut = u == Zero<Float>() || v == Zero<Float>() || w == Zero<Float>();
            return true;
        }

        // A crossing of the ray's line with a facet: an entry where the facet faces the ray
        struct Crossing
        {
            Float distance;
            UInt_32 facet;
            bool entry;
            // exactly on an edge of its facet, where the facets that share the edge all find it
            bool onEdge;
        };

        // The crossings ahead of the ray's start, nearest first, as many as fit: beyond those left out, crossings are
        // missing (knownUntil), of which it keeps how often they leave the mesh more than they enter it
        class Crossings
        {
        public:
            // From here on, crossings may be missing: positive infinity where all fitted
            Float knownUntil = Infinity<Float>();

            // exits minus entries among the crossings left out
            Int leftOutWinding = Zero<Int>();

            [[nodiscard]] ASizeT size() const noexcept
            {
                return count;
            }

            [[nodiscard]] const Crossing& operator[](const ASizeT index) const noexcept
            {
                return crossings[index];
            }

            // A facet that lies in several leaves (a tree whose planes split them) is found in each: once
            void add(const Crossing& crossing) noexcept
            {
                if (!(crossing.distance < knownUntil))
                {
                    leaveOut(crossing);
                    return;
                }
                for (auto index = count; index > Zero<ASizeT>()
                     && crossings[index - One<ASizeT>()].distance >= crossing.distance; --index)
                {
                    if (crossings[index - One<ASizeT>()].facet == crossing.facet)
                    {
                        return;
                    }
                }
                if (count == Mesh::MaxCrossings)
                {
                    // the farthest one is left out, and with it whatever lies as far
                    if (crossing.distance >= crossings[count - One<ASizeT>()].distance)
                    {
                        knownUntil = crossing.distance;
                        leaveOut(crossing);
                        return;
                    }
                    knownUntil = crossings[count - One<ASizeT>()].distance;
                    while (count > Zero<ASizeT>() && crossings[count - One<ASizeT>()].distance >= knownUntil)
                    {
                        leaveOut(crossings[--count]);
                    }
                }
                auto position = count++;
                for (; position > Zero<ASizeT>() && crossing.distance < crossings[position - One<ASizeT>()].distance;
                       --position)
                {
                    crossings[position] = crossings[position - One<ASizeT>()];
                }
                crossings[position] = crossing;
            }

        private:
            std::array<Crossing, Mesh::MaxCrossings> crossings;
            ASizeT count = Zero<ASizeT>();

            // The facets left out last, by their low bits (set up by the first one: few rays leave any out): a facet
            // found again in another leaf counts once. Two facets of the same low bits left out in turn, each found
            // twice, would still count twice.
            static constexpr ASizeT LeftOutSlots = 256;
            static constexpr UInt_32 NoFacet = ~UInt_32{0};
            std::array<UInt_32, LeftOutSlots> leftOut;
            bool leavesOut = false;

            void leaveOut(const Crossing& crossing) noexcept
            {
                if (!leavesOut)
                {
                    leftOut.fill(NoFacet);
                    leavesOut = true;
                }
                auto& slot = leftOut[crossing.facet % LeftOutSlots];
                if (slot == crossing.facet)
                {
                    return;
                }
                slot = crossing.facet;
                leftOutWinding += crossing.entry ? NegativeOne<Int>() : One<Int>();
            }
        };

        // Calls visit with the range in the tree's leafGeometry of each leaf whose box the ray overlaps, in no
        // particular order
        template <typename Visit>
        void forEachLeafAlong(const KDTreeRoot& root, const RayCast& rayCast, const Visit& visit) noexcept
        {
            if (!primitives::overlaps(rayCast, root.rootBounding))
            {
                return;
            }
            constexpr auto Width = KDTreeWideNode::Width;
            constexpr auto Levels = KDTreeWideNode::Levels;
            // as WideKDTreeTraverser's any-hit queries: up to Width pushed per node, one of them popped
            constexpr auto StackSize = (Width - 1) * ((KDTreeRoot::MaxDepth - 1 + Levels - 1) / Levels) + 1;
            std::array<KDTreeLink, StackSize> deferred;
            auto deferredCount = Zero<ASizeT>();
            const auto ray = KDTreeWideRay(rayCast.ray);
            auto link = root.wideRootLink;
            while (true)
            {
                if (KDTreeRoot::isLeaf(link))
                {
                    const auto& leaf = root.leaves[link & ~KDTreeRoot::LeafFlag];
                    visit(static_cast<ASizeT>(leaf.offset), static_cast<ASizeT>(leaf.offset) + leaf.count);
                }
                else
                {
                    const auto& node = root.wideNodes[link];
                    assert(deferredCount + Width <= deferred.size());
                    for (auto hits = overlappedLanes(rayCast, ray, node); hits != 0; hits &= hits - 1)
                    {
                        deferred[deferredCount++] = node.links[static_cast<ASizeT>(std::countr_zero(hits))];
                    }
                }
                if (deferredCount == Zero<ASizeT>())
                {
                    return;
                }
                link = deferred[--deferredCount];
            }
        }
    }

    Float4 Mesh::uvAndDistanceAt(const FacetNormals& planes, const RayCast& rayCast, const Float distance) noexcept
    {
        // Havel's planes give the point's coordinates by a dot product with it
        const auto along = Float4(distance);
        const auto point = replaceW(rayCast.ray.origin + along * rayCast.ray.direction, One<Float>());
        return xz_xz(xy_xy(dotv(point, planes.v1), dotv(point, planes.v2)), along);
    }

    SpanBound Mesh::boundAt(const RayCast& rayCast, const Float distance, const UInt_32 facet) const noexcept
    {
        auto bound = SpanBound{distance, facet, Zero<UInt_32>(), false, false};
        // a branch: most meshes are cut out nowhere, and what began before the ray's start isn't seen
        if (!cutouts.empty() && distance > NegativeInfinity<Float>())
        {
            if (const auto* const mask = cutouts[facetMaterials[facet]].get())
            {
                const auto uvAndDistance = uvAndDistanceAt(planesOf(facet), rayCast, distance);
                bound.cutOut =
                    !mask->covers(texCoordsAt(surfaces[facet], xxxx(uvAndDistance), yyyy(uvAndDistance)));
            }
        }
        return bound;
    }

    FacetNormals Mesh::planesOf(const ASizeT facet) const noexcept
    {
        return planeNormals.empty() ? facetPlanes(corners(facet)) : planeNormals[facet];
    }

    void Mesh::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        if (!closed)
        {
            return;
        }
        // the line within the mesh's box: crossings lie there, the spans of those ahead to its end
        const auto box = crossings(rayCast.ray, bounding);
        const auto boxEntry = x(box);
        const auto boxExit = y(box);
        if (!(boxEntry <= boxExit) || !(boxExit > Zero<Float>()))
        {
            return;
        }
        const auto extent = boxExit - boxEntry;

        // all crossings ahead, the ray's own facet left out; no reach, no culling, near a facet's edges watertight
        Crossings found;
        // on one of its facets, or somewhere on it (a CSG form's operand that borrows the mesh)
        const auto originId = y(rayCast.originIds);
        auto startsOnFacet = false;
        const auto startsSomewhere = originId == reinterpret_cast<Size2::ValueType>(this);
        const auto loose = looseTolerance() * extent;
        // crossings behind the start count only where they may be its own
        const auto lowest = startsSomewhere ? -loose : Zero<Float>();
        // the facets whose coordinates may be off by their rounding decide by the watertight test
        const auto rounding = coordinateRounding();
        const auto originMagnitudes = abs(rayCast.ray.origin);
        const auto directionMagnitudes = abs(rayCast.ray.direction);
        const auto originLength = x(originMagnitudes) + y(originMagnitudes) + z(originMagnitudes);
        const auto directionLength = x(directionMagnitudes) + y(directionMagnitudes) + z(directionMagnitudes);
        const auto exactRay = watertightRay(rayCast.ray);
        const auto addExact = [&](const UInt_32 facet)
        {
            auto distance = Zero<Float>();
            auto entry = false;
            auto onEdge = false;
            if (watertightCrossing(exactRay, corners(facet), distance, entry, onEdge) && distance > lowest)
            {
                found.add(Crossing{distance, facet, entry, onEdge});
            }
        };
        if (graph)
        {
            const auto& root = *graph;
            const auto line = RayCast(rayCast.ray, rayCast.cullingMask, Zero<Size2>(), Infinity<Float>());
            const auto blockRay = FacetBlockRay(rayCast.ray);
            const auto farthest = FacetLanes{std::numeric_limits<Float>::max()};
            forEachLeafAlong(root, line, [&](const ASizeT begin, const ASizeT end)
            {
                auto originEntry = NoEntry;
                if (originId != Zero<Size2::ValueType>())
                {
                    for (auto entry = begin; entry < end; ++entry)
                    {
                        if (reinterpret_cast<Size2::ValueType>(root.leafGeometry[entry]) == originId)
                        {
                            originEntry = entry;
                            startsOnFacet = true;
                        }
                    }
                }
                for (auto first = begin / BlockWidth * BlockWidth; first < end; first += BlockWidth)
                {
                    const auto candidates = candidateLanes(first, begin, end, originEntry);
                    const auto& block = leafPlaneNormalBlocks[first / BlockWidth];
                    const auto test = intersectionsHavel(block, blockRay, farthest, candidates, false, false);
                    // the coordinates, each with the bound of its rounding: inside by more is a crossing, near the
                    // edges the watertight test decides
                    const auto u = test.detU / test.determinant;
                    const auto v = test.detV / test.determinant;
                    const auto distance = test.detT / test.determinant;
                    const auto reach = multiplyAdd(abs(distance), FacetLanes{directionLength},
                                                   FacetLanes{originLength});
                    const auto roundingU = FacetLanes{rounding}
                        * multiplyAdd(reach, abs(block.v1[0]) + abs(block.v1[1]) + abs(block.v1[2]),
                                      abs(block.v1[3]));
                    const auto roundingV = FacetLanes{rounding}
                        * multiplyAdd(reach, abs(block.v2[0]) + abs(block.v2[1]) + abs(block.v2[2]),
                                      abs(block.v2[3]));
                    const auto rest = One<FacetLanes>() - (u + v);
                    const auto ahead = distance > FacetLanes{lowest};
                    const auto near = (u + roundingU >= Zero<FacetLanes>()) & (v + roundingV >= Zero<FacetLanes>())
                        & (rest + roundingU + roundingV >= Zero<FacetLanes>()) & ahead;
                    const auto lanes = candidates & static_cast<unsigned>(isNegative(near));
                    if (lanes == 0)
                    {
                        continue;
                    }
                    const auto inside = (u >= roundingU) & (v >= roundingV) & (rest >= roundingU + roundingV);
                    const auto sure = static_cast<unsigned>(isNegative(inside));
                    const auto entries = static_cast<unsigned>(isNegative(test.determinant));
                    for (auto remaining = lanes; remaining != 0; remaining &= remaining - 1)
                    {
                        const auto lane = std::countr_zero(remaining);
                        const auto facet = static_cast<UInt_32>(facetOfEntry(first + static_cast<ASizeT>(lane)));
                        if ((sure >> lane & 1u) != 0)
                        {
                            found.add(Crossing{distance[lane], facet, (entries >> lane & 1u) != 0, false});
                        }
                        else
                        {
                            addExact(facet);
                        }
                    }
                }
            });
        }
        else
        {
            for (auto facet = Zero<ASizeT>(); facet < planeNormals.size(); ++facet)
            {
                if (reinterpret_cast<Size2::ValueType>(static_cast<const GeometryNode*>(&facetNodes[facet])) == originId)
                {
                    startsOnFacet = true;
                    continue;
                }
                // the Havel test's determinants (nearestIntersectionHavel), the coordinates with the bounds of their
                // rounding as in the leaves' blocks
                const auto& normals = planeNormals[facet];
                const auto determinant = dot3v(normals.v0, rayCast.ray.direction);
                const auto detT = -dotv(normals.v0, rayCast.ray.origin);
                const auto point = multiplyAdd(rayCast.ray.origin, determinant, rayCast.ray.direction * detT);
                const auto coordinates = xz_xz(xy_xy(dotv(point, normals.v1), dotv(point, normals.v2)), detT) /
                    determinant;
                const auto u = x(coordinates);
                const auto v = y(coordinates);
                const auto distance = z(coordinates);
                const auto reach = vectorization::abs(distance) * directionLength + originLength;
                const auto planeU = abs(normals.v1);
                const auto planeV = abs(normals.v2);
                const auto roundingU = rounding * (reach * (x(planeU) + y(planeU) + z(planeU)) + w(planeU));
                const auto roundingV = rounding * (reach * (x(planeV) + y(planeV) + z(planeV)) + w(planeV));
                const auto rest = One<Float>() - (u + v);
                if (!(u + roundingU >= Zero<Float>() && v + roundingV >= Zero<Float>()
                    && rest + roundingU + roundingV >= Zero<Float>() && distance > lowest))
                {
                    continue;
                }
                if (u >= roundingU && v >= roundingV && rest >= roundingU + roundingV)
                {
                    found.add(Crossing{distance, static_cast<UInt_32>(facet), x(determinant) < Zero<Float>(), false});
                }
                else
                {
                    addExact(static_cast<UInt_32>(facet));
                }
            }
        }

        // The crossings in groups of one distance, each entering or leaving by the way most of its crossings go (none
        // where as many enter as leave: a ray that grazes the surface), at the first crossing that goes that way. Those
        // on an edge are one crossing that its facets all found, by the way most of them go; the others are a surface
        // each (two shells whose faces coincide and face the same way are entered twice there: taken as one, the ray
        // counted as inside before them)
        struct Group
        {
            Float distance;
            const Crossing* entry;
            const Crossing* exit;
            Int net;
        };
        std::array<Group, Mesh::MaxCrossings> groups;
        auto groupCount = Zero<ASizeT>();
        const auto tolerance = crossingTolerance();
        for (auto next = Zero<ASizeT>(); next < found.size();)
        {
            auto& group = groups[groupCount++];
            group = Group{found[next].distance, nullptr, nullptr, Zero<Int>()};
            const auto within = tolerance * max(vectorization::abs(group.distance), extent);
            auto onEdges = Zero<Int>();
            for (; next < found.size() && found[next].distance - group.distance <= within; ++next)
            {
                const auto& candidate = found[next];
                (candidate.onEdge ? onEdges : group.net) += candidate.entry ? One<Int>() : NegativeOne<Int>();
                auto& firstOfWay = candidate.entry ? group.entry : group.exit;
                firstOfWay = firstOfWay ? firstOfWay : &candidate;
            }
            group.net += (onEdges > Zero<Int>() ? One<Int>() : Zero<Int>())
                - (onEdges < Zero<Int>() ? One<Int>() : Zero<Int>());
        }

        // The ray's own crossing is left out: on a facet, by the facet and those at the start (the facets beside it at
        // an edge), somewhere on the mesh the one nearest to the start; then those behind it
        auto own = groupCount;
        for (auto i = Zero<ASizeT>(); startsSomewhere && i < groupCount; ++i)
        {
            if (vectorization::abs(groups[i].distance) <= loose
                && (own == groupCount || vectorization::abs(groups[i].distance) < vectorization::abs(
                    groups[own].distance)))
            {
                own = i;
            }
        }
        const auto start = startsOnFacet ? tolerance * extent : Zero<Float>();

        // The changes of the inside along the ray
        struct Change
        {
            const Crossing* crossing;
            bool entry;
        };
        std::array<Change, Mesh::MaxCrossings> changes;
        auto changeCount = Zero<ASizeT>();
        for (auto i = Zero<ASizeT>(); i < groupCount; ++i)
        {
            const auto& group = groups[i];
            if (group.net == Zero<Int>() || i == own || group.distance <= start)
            {
                continue;
            }
            const auto change = Change{group.net > Zero<Int>() ? group.entry : group.exit, group.net > Zero<Int>()};
            for (auto times = vectorization::abs(group.net); times > Zero<Int>(); --times)
            {
                changes[changeCount++] = change;
            }
        }

        // inside the mesh where the winding number is positive: at the start, how often the line leaves it ahead more
        // than it enters it (negative within a fold that turns the surface inside out, 2 where it passes through
        // itself)
        auto winding = found.leftOutWinding;
        for (auto i = Zero<ASizeT>(); i < changeCount; ++i)
        {
            winding += changes[i].entry ? NegativeOne<Int>() : One<Int>();
        }

        auto entryDistance = NegativeInfinity<Float>();
        auto entrySurface = Zero<UInt_32>();
        for (auto i = Zero<ASizeT>(); i < changeCount; ++i)
        {
            const auto& [crossing, entering] = changes[i];
            const auto before = winding > Zero<Int>();
            winding += entering ? One<Int>() : NegativeOne<Int>();
            if (const auto after = winding > Zero<Int>(); !before && after)
            {
                entryDistance = crossing->distance;
                entrySurface = crossing->facet;
            }
            else if (before && !after)
            {
                if (outOfReach(rayCast, entryDistance))
                {
                    return;
                }
                spansOut.add(
                    boundAt(rayCast, entryDistance, entrySurface),
                    boundAt(rayCast, crossing->distance, crossing->facet)
                );
            }
        }
        if (winding > Zero<Int>() && !outOfReach(rayCast, entryDistance))
        {
            // the inside goes on beyond the crossings known (too many of them, or one that rounding let pass): the exit
            // is unknown, at their end
            spansOut.add(
                boundAt(rayCast, entryDistance, entrySurface),
                SpanBound{found.knownUntil, Zero<UInt_32>(), Zero<UInt_32>(), false, false}
            );
        }
        spansOut.knownUntil = min(spansOut.knownUntil, found.knownUntil);
    }

    void Mesh::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto facet = static_cast<ASizeT>(bound.surface);
        const auto normals = planesOf(facet);
        const auto uvAndDistance = uvAndDistanceAt(normals, rayCast, bound.distance);
        // as it was: a bound's hit names no material of the mesh (CSG forms number their operands' materials)
        facetIntersectionAt(
            surfaces[facet], zeroW(normals.v0), uvAndDistance, rayCast, &facetNodes[facet], intersectionOut
        );
    }

    std::unique_ptr<Mesh> Mesh::buildCubeMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));

        mesh->vertices.reserve(8);
        mesh->vertices.push_back(oneW(NegativeOne<Float4>()));
        mesh->vertices.push_back(Float4(NegativeOne<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()));
        mesh->vertices.push_back(Float4(One<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()));
        mesh->vertices.push_back(Float4(One<Float>(), NegativeOne<Float>(), NegativeOne<Float>(), One<Float>()));
        mesh->vertices.push_back(Float4(NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()));
        mesh->vertices.push_back(Float4(NegativeOne<Float>(), One<Float>(), One<Float>(), One<Float>()));
        mesh->vertices.push_back(One<Float4>());
        mesh->vertices.push_back(Float4(One<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()));

        mesh->facetIndices.reserve(12);
        // 2 x bottom facets
        mesh->facetIndices.push_back(UInt3(0, 2, 1));
        mesh->facetIndices.push_back(UInt3(2, 0, 3));
        // 2 x top facets
        mesh->facetIndices.push_back(UInt3(4, 5, 6));
        mesh->facetIndices.push_back(UInt3(6, 7, 4));
        // 2 x left facets
        mesh->facetIndices.push_back(UInt3(0, 1, 5));
        mesh->facetIndices.push_back(UInt3(5, 4, 0));
        // 2 x front facets
        mesh->facetIndices.push_back(UInt3(1, 2, 6));
        mesh->facetIndices.push_back(UInt3(6, 5, 1));
        // 2 x right facets
        mesh->facetIndices.push_back(UInt3(2, 3, 7));
        mesh->facetIndices.push_back(UInt3(7, 6, 2));
        // 2 x back facets
        mesh->facetIndices.push_back(UInt3(3, 0, 4));
        mesh->facetIndices.push_back(UInt3(4, 7, 3));

        mesh->setupMesh();
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsOrtho(
            mesh->vertices, mesh->facetIndices, Float4{
                One<Float>(), One<Float>(), Zero<Float>(), static_cast<Float>(0.25)
            },
            Float4{Zero<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.25)}, texCoords
        );
        mesh->setSurfaces(texCoords);

        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::buildPlaneMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));

        mesh->vertices.reserve(4);
        mesh->vertices.push_back(Float4{NegativeOne<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()});
        mesh->vertices.push_back(Float4{NegativeOne<Float>(), One<Float>(), Zero<Float>(), One<Float>()});
        mesh->vertices.push_back(Float4{One<Float>(), One<Float>(), Zero<Float>(), One<Float>()});
        mesh->vertices.push_back(Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()});

        mesh->facetIndices.reserve(2);
        mesh->facetIndices.push_back(UInt3{0, 1, 2});
        mesh->facetIndices.push_back(UInt3{2, 3, 0});

        mesh->setupMesh();
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsOrtho(
            mesh->vertices, mesh->facetIndices, Float4{One<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
            Float4{Zero<Float>(), One<Float>(), Zero<Float>(), Half<Float>()}, texCoords
        );
        mesh->setSurfaces(texCoords);

        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::buildTriangleMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));

        mesh->vertices.reserve(3);
        mesh->vertices.push_back(Float4{-Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()});
        mesh->vertices.push_back(Float4{Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()});
        mesh->vertices.push_back(Float4{Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()});

        mesh->facetIndices.push_back(UInt3{0, 1, 2});

        mesh->setupMesh();
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsOrtho(
            mesh->vertices, mesh->facetIndices, Float4{One<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
            Float4{Zero<Float>(), One<Float>(), Zero<Float>(), Half<Float>()}, texCoords
        );
        mesh->setSurfaces(texCoords);

        return mesh;
    }

    namespace
    {
        // The file's text as text mode gives it (its line ends as \n), in one read
        [[nodiscard]] bool readMeshFileContent(const std::string& filename, std::string& stringOut)
        {
            std::ifstream file{filename};
            if (!file.is_open())
            {
                return false;
            }
            file.seekg(0, std::ios::end);
            const auto size = file.tellg();
            file.seekg(0, std::ios::beg);
            if (size < 0)
            {
                return false;
            }
            stringOut.resize(static_cast<std::size_t>(size));
            // fewer characters than the file's bytes where its lines end with \r\n
            file.read(stringOut.data(), static_cast<std::streamsize>(stringOut.size()));
            stringOut.resize(static_cast<std::size_t>(file.gcount()));
            return true;
        }
    }

    std::unique_ptr<Mesh> Mesh::buildLoftMesh(
        std::vector<Float2> bottom, std::vector<Float2> top,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer, const std::function<Float4(const Float2&)>& topPlacement,
        const std::vector<std::array<Float4, 8>>& slabs
    )
    {
        assert(bottom.size() >= 3 && top.size() >= 3);
        // 8 points of an outline from the first (x and z in the lanes' x and y) and the 8 points after them, zeros past
        // its end
        const auto outlineLanes = [](const std::vector<Float2>& outline, const ASizeT first, Float3x8& points,
                                     Float3x8& nexts)
        {
            const auto count = outline.size();
            Float3 at[Float8::SIZE];
            Float3 after[Float8::SIZE];
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto index = first + lane;
                at[lane] = convert<Float3>(select(index < count, convert<Float4>(outline[index % count]),
                                                  Zero<Float4>()));
                after[lane] =
                    convert<Float3>(
                        select(index < count, convert<Float4>(outline[(index + 1) % count]), Zero<Float4>()));
            }
            points = Float3x8(at);
            nexts = Float3x8(after);
        };

        // both counterclockwise in (x, z): a positive signed area, the sum of the edges' cross products 8 at a time
        const auto counterclockwise = [&outlineLanes](std::vector<Float2>& outline)
        {
            auto doubleAreas = Zero<Float8>();
            for (auto first = Zero<ASizeT>(); first < outline.size(); first += Float8::SIZE)
            {
                Float3x8 points, nexts;
                outlineLanes(outline, first, points, nexts);
                doubleAreas += points.soaX * nexts.soaY - nexts.soaX * points.soaY;
            }
            if (horizontalSum(doubleAreas) < Zero<Float>())
            {
                std::ranges::reverse(outline);
            }
        };
        counterclockwise(bottom);
        counterclockwise(top);

        // the angles of the edges' outward normals (each edge's direction turned clockwise: (z, -x)), relative to the
        // bottom's first edge's in [0, 2 pi), 8 edges at a time
        // in blocks of 8 edges; the lanes beyond the outline's edges hold anything
        using AngleBlocks = std::vector<Float8, AlignedAllocator<Float8>>;
        const auto normalAngles = [&outlineLanes](const std::vector<Float2>& outline)
        {
            const auto count = outline.size();
            AngleBlocks angles((count + Float8::SIZE - One<ASizeT>()) / Float8::SIZE);
            for (auto first = Zero<ASizeT>(); first < count; first += Float8::SIZE)
            {
                Float3x8 points, nexts;
                outlineLanes(outline, first, points, nexts);
                // the angle of the point (x, z) lane-wise
                angles[first / Float8::SIZE] = vectorization::atan2(nexts.soaY - points.soaY, points.soaX - nexts.soaX);
            }
            return angles;
        };
        auto bottomBlocks = normalAngles(bottom);
        auto topBlocks = normalAngles(top);
        const auto firstAngle = bottomBlocks[0][0];
        const auto toRelative = [firstAngle](AngleBlocks& angles)
        {
            const auto fullTurn = Float8(Two<Float>() * Pi<Float>());
            for (auto& block : angles)
            {
                const auto relative = block - Float8(firstAngle);
                block = select(relative < Zero<Float8>(), relative + fullTurn, relative);
            }
        };
        toRelative(bottomBlocks);
        toRelative(topBlocks);
        // the first edge's own angle is 0, whatever the rounding
        bottomBlocks[0][0] = Zero<Float>();
        const auto angleOf = [](const AngleBlocks& angles, const ASizeT edge)
        {
            return angles[edge / Float8::SIZE][edge % Float8::SIZE];
        };

        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        const auto bottomCount = bottom.size();
        const auto topCount = top.size();
        // the side's points (the bottom's, then the top's), then the caps' own
        // an outline's point (x, z) at the height
        const auto pointAt = [](const Float2& point, const Float height)
        {
            return swizzle<0, 2, 1, 3>(convert<Float4>(point)) + Float4(Zero<Float>(), height, Zero<Float>(),
                                                                        One<Float>());
        };
        for (const auto& point : bottom)
        {
            mesh->vertices.push_back(pointAt(point, NegativeOne<Float>()));
        }
        const auto topAt = [&](const Float2& point)
        {
            return topPlacement
                       ? convert<Float4>(convert<Float3>(topPlacement(point)), One<Float>())
                       : pointAt(point, One<Float>());
        };
        for (const auto& point : top)
        {
            mesh->vertices.push_back(topAt(point));
        }
        const auto bottomCap = static_cast<UInt_32>(mesh->vertices.size());
        for (const auto& point : bottom)
        {
            mesh->vertices.push_back(pointAt(point, NegativeOne<Float>()));
        }
        const auto topCap = static_cast<UInt_32>(mesh->vertices.size());
        for (const auto& point : top)
        {
            mesh->vertices.push_back(topAt(point));
        }

        // the top's edge with the smallest relative angle starts at its point farthest out along the bottom's first
        // edge's normal; from there, the edges of both outlines in the order of their normals' angles: each edge with
        // the current point of the other outline is a facet of the hull
        auto firstTopEdge = Zero<ASizeT>();
        for (auto edge = One<ASizeT>(); edge < topCount; ++edge)
        {
            if (angleOf(topBlocks, edge) < angleOf(topBlocks, firstTopEdge))
            {
                firstTopEdge = edge;
            }
        }
        const auto bottomIndex = [&](const ASizeT i) { return static_cast<UInt_32>(i % bottomCount); };
        const auto topIndex = [&](const ASizeT j)
        {
            return static_cast<UInt_32>(bottomCount + (firstTopEdge + j) % topCount);
        };
        auto i = Zero<ASizeT>();
        auto j = Zero<ASizeT>();
        while (i < bottomCount || j < topCount)
        {
            const auto bottomNext = j >= topCount
                || (i < bottomCount && angleOf(bottomBlocks, i) <= angleOf(topBlocks, (firstTopEdge + j) % topCount));
            if (bottomNext)
            {
                mesh->facetIndices.push_back(UInt3(bottomIndex(i), bottomIndex(i + 1), topIndex(j)));
                ++i;
            }
            else
            {
                mesh->facetIndices.push_back(UInt3(bottomIndex(i), topIndex(j + 1), topIndex(j)));
                ++j;
            }
        }
        // the caps as fans
        for (auto k = One<UInt_32>(); k + 1 < static_cast<UInt_32>(bottomCount); ++k)
        {
            mesh->facetIndices.push_back(UInt3(bottomCap, bottomCap + k, bottomCap + k + 1));
        }
        for (auto k = One<UInt_32>(); k + 1 < static_cast<UInt_32>(topCount); ++k)
        {
            mesh->facetIndices.push_back(UInt3(topCap, topCap + k, topCap + k + 1));
        }

        // each facet counterclockwise seen from outside: its normal away from a point inside the convex hull
        auto inside = Zero<Float4>();
        for (const auto& vertex : mesh->vertices)
        {
            inside += vertex;
        }
        inside = inside / static_cast<Float>(mesh->vertices.size());
        for (auto& indices : mesh->facetIndices)
        {
            const auto& v0 = mesh->vertices[x(indices)];
            const auto& v1 = mesh->vertices[y(indices)];
            const auto& v2 = mesh->vertices[z(indices)];
            if (const auto normal = cross3(v1 - v0, v2 - v0);
                dot3(normal, (v0 + v1 + v2) / static_cast<Float>(3) - inside) < Zero<Float>())
            {
                indices = UInt3(x(indices), z(indices), y(indices));
            }
        }

        for (const auto& slab : slabs)
        {
            auto center = Zero<Float4>();
            for (const auto& corner : slab)
            {
                center += corner;
            }
            center = center / static_cast<Float>(slab.size());
            // the slabs' six faces, each with points of its own, two triangles counterclockwise seen from outside: away
            // from the slab's center
            constexpr std::array<std::array<ASizeT, 4>, 6> SlabFaces{
                {
                    {0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}
                }
            };
            for (const auto& face : SlabFaces)
            {
                const auto first = static_cast<UInt_32>(mesh->vertices.size());
                for (const auto corner : face)
                {
                    mesh->vertices.push_back(convert<Float4>(convert<Float3>(slab[corner]), One<Float>()));
                }
                const auto normal = cross3(slab[face[1]] - slab[face[0]], slab[face[2]] - slab[face[0]]);
                const auto outward = dot3(normal, slab[face[0]] - center) >= Zero<Float>();
                mesh->facetIndices.push_back(outward
                                                 ? UInt3(first, first + 1, first + 2)
                                                 : UInt3(first, first + 2, first + 1));
                mesh->facetIndices.push_back(outward
                                                 ? UInt3(first, first + 2, first + 3)
                                                 : UInt3(first, first + 3, first + 2));
            }
        }

        mesh->setupMesh(false);
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsOrtho(
            mesh->vertices, mesh->facetIndices, Float4{Half<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
            Float4{Zero<Float>(), Zero<Float>(), -Half<Float>(), Half<Float>()}, texCoords
        );
        mesh->setSurfaces(texCoords);
        return mesh;
    }

    namespace
    {
        // The materials of what is generated
        [[nodiscard]] Float3 colorOf(const double red, const double green, const double blue) noexcept
        {
            return Float3(static_cast<Float>(red), static_cast<Float>(green), static_cast<Float>(blue));
        }

        [[nodiscard]] MeshMaterial matte(const char* const name, const Float3& color, const double translucency = 0.0)
        {
            MeshMaterial material;
            material.name = name;
            material.diffuse = color;
            material.translucency = static_cast<Float>(translucency);
            return material;
        }

        [[nodiscard]] MeshMaterial bareEarth()
        {
            return matte(Mesh::TreeEarthMaterial, colorOf(0.055, 0.036, 0.022));
        }
    }

    std::unique_ptr<Mesh> Mesh::buildLandscapeMesh(
        const HeightGrid& ground, const Float depth,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer, const DugGround& dug
    )
    {
        const auto columns = ground.getColumns();
        const auto rows = ground.getRows();
        const auto cellColumns = columns - One<ASizeT>();
        const auto cellRows = rows - One<ASizeT>();
        const auto bottom = min(ground.lowest(), dug.lowest()) - depth;
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        auto& vertices = mesh->vertices;
        auto& indices = mesh->facetIndices;

        // the ground, then the sides (a pair of points per grid point, above and below), then the bottom around its
        // middle
        const auto around = Two<ASizeT>() * (cellColumns + cellRows);
        const auto sides = columns * rows;
        const auto below = sides + Two<ASizeT>() * (around + static_cast<ASizeT>(4));
        const auto dugPoints = below + around + One<ASizeT>();
        vertices.resize(dugPoints + dug.points.size());
        std::ranges::copy(dug.points, vertices.begin() + static_cast<std::ptrdiff_t>(dugPoints));
        const auto sideFacets = Two<ASizeT>() * cellColumns * cellRows;
        const auto dugFacets = sideFacets + static_cast<ASizeT>(3) * around;
        indices.resize(dugFacets + dug.facets.size() - Two<ASizeT>() * dug.cells.size());
#pragma omp parallel for
        for (auto j = 0; j < static_cast<int>(rows); ++j)
        {
            const auto row = static_cast<ASizeT>(j);
            const auto place = row * ground.getStride();
            const auto* const heights = ground.getHeights().data() + place;
            for (auto i = Zero<ASizeT>(); i < columns; ++i)
            {
                vertices[row * columns + i] =
                    Float4(ground.getXs()[place + i], heights[i], ground.getZs()[place + i], One<Float>());
            }
            if (row == cellRows)
            {
                continue;
            }
            const auto* const next = heights + ground.getStride();
            for (auto i = Zero<ASizeT>(); i < cellColumns; ++i)
            {
                // counterclockwise seen from above, x to the right and z down
                const auto first = static_cast<UInt_32>(row * columns + i);
                const auto under = first + static_cast<UInt_32>(columns);
                const auto falling = std::abs(heights[i] - next[i + 1]) <= std::abs(heights[i + 1] - next[i]);
                const auto facet = Two<ASizeT>() * (row * cellColumns + i);
                indices[facet] = UInt3(first, under, falling ? under + 1u : first + 1u);
                indices[facet + One<ASizeT>()] =
                    falling ? UInt3(first, under + 1u, first + 1u) : UInt3(first + 1u, under, under + 1u);
            }
        }

        // the edge's points in turn, counterclockwise seen from above: along the front (z at its most) to the right,
        // the right side back, the back to the left, the left side forth
        auto vertex = sides;
        auto facet = sideFacets;
        auto bottomVertex = below;
        const auto middle = static_cast<UInt_32>(below + around);
        const auto side = [&](const ASizeT from, const std::ptrdiff_t step, const ASizeT cells)
        {
            for (auto k = Zero<ASizeT>(); k <= cells; ++k)
            {
                const auto& above = vertices[from + static_cast<ASizeT>(step * static_cast<std::ptrdiff_t>(k))];
                const auto under = blend<false, true, false, false>(above, Float4(bottom));
                const auto at = static_cast<UInt_32>(vertex);
                vertices[vertex++] = above;
                vertices[vertex++] = under;
                if (k == cells)
                {
                    continue;
                }
                indices[facet++] = UInt3(at + 1u, at + 3u, at + 2u);
                indices[facet++] = UInt3(at + 1u, at + 2u, at);
                // the bottom's, seen from below
                const auto own = static_cast<UInt_32>(bottomVertex);
                vertices[bottomVertex++] = under;
                indices[facet++] = UInt3(own + 1u == middle ? static_cast<UInt_32>(below) : own + 1u, own, middle);
            }
        };
        const auto stride = static_cast<std::ptrdiff_t>(columns);
        side(cellRows * columns, 1, cellColumns);
        side(rows * columns - One<ASizeT>(), -stride, cellRows);
        side(cellColumns, -1, cellColumns);
        side(Zero<ASizeT>(), stride, cellRows);
        vertices[middle] = Float4(Zero<Float>(), bottom, Zero<Float>(), One<Float>());

        // the dug cells' facets: two each in the place of those they had, the others after all
        if (std::ranges::find(dug.bare, true) != dug.bare.end())
        {
            mesh->materials.push_back(bareEarth());
            mesh->facetMaterials.assign(indices.size(), Zero<UInt_32>());
        }
        for (auto index = Zero<ASizeT>(); index < dug.facets.size(); ++index)
        {
            const auto cell = index / Two<ASizeT>();
            const auto place = cell < dug.cells.size()
                                   ? Two<ASizeT>() * dug.cells[cell] + index % Two<ASizeT>()
                                   : dugFacets + index - Two<ASizeT>() * dug.cells.size();
            const auto& corners = dug.facets[index];
            // (their own points lie after all others)
            const auto own = corners > UInt3(static_cast<UInt_32>(sides - One<ASizeT>()));
            indices[place] = corners + (own & UInt3(static_cast<UInt_32>(dugPoints - sides)));
            if (dug.bare[index])
            {
                mesh->facetMaterials[place] = One<UInt_32>();
            }
        }

        mesh->setupMesh(false, nullptr, true);
        std::vector<FacetTexCoords4> texCoords;
        const auto perSide = One<Float2>() / (ground.getSpacing()
            * Float2(static_cast<Float>(cellColumns), static_cast<Float>(cellRows)));
        computeTexCoordsOrtho(
            mesh->vertices, mesh->facetIndices, Float4{x(perSide), Zero<Float>(), Zero<Float>(), Half<Float>()},
            Float4{Zero<Float>(), Zero<Float>(), -y(perSide), Half<Float>()}, texCoords
        );
        mesh->setSurfaces(texCoords);
        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::loadFromOffFile(
        const std::string& filename, const bool flipNormals,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        if (filename.empty())
        {
            Log.error([] { return "File name is empty"; });
            return mesh;
        }

        std::string fileContent;
        if (!readMeshFileContent(filename, fileContent))
        {
            Log.error([fn = filename] { return "Failed to open " + fn; });
            return mesh;
        }
        Log.info([sz = fileContent.size(), fn = filename]
        {
            return "Loaded " + std::to_string(sz) + " bytes from file " + fn;
        });

        std::string error;
        if (!parseOFF(fileContent, mesh->vertices, mesh->facetIndices, error))
        {
            Log.error([fn = filename, error] { return "File " + fn + " is not a mesh's OFF-file: " + error; });
            return mesh;
        }
        const auto verticesCount = mesh->vertices.size();
        const auto facetsCount = mesh->facetIndices.size();
        if (flipNormals)
        {
            for (auto& indices : mesh->facetIndices)
            {
                indices = xzy(indices);
            }
        }

        mesh->setupMesh();
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsSpherical(mesh->vertices, mesh->facetIndices, texCoords);
        mesh->setSurfaces(texCoords);

        Log.info([fn = filename, vc = verticesCount, fc = facetsCount]
        {
            return "loaded " + fn + ": " + std::to_string(vc) + " vertices, " + std::to_string(fc) + " faces";
        });

        return mesh;
    }

    namespace
    {
        // The materials an OBJ file names, in its order, as its libraries beside it describe them: the first
        // description of a name counts, a material without one has the defaults
        [[nodiscard]] std::vector<MeshMaterial> loadObjMaterials(const std::string& filename, const ObjModel& model)
        {
            std::vector<MeshMaterial> described;
            const auto folder = filename.substr(0, filename.find_last_of("/\\") + 1);
            for (const auto& library : model.libraries)
            {
                std::string content;
                if (!readMeshFileContent(folder + library, content))
                {
                    Log.warn([fn = filename, library] { return fn + ": its library " + library + " doesn't open"; });
                    continue;
                }
                std::vector<std::string> warnings;
                auto read = parseMTL(content, warnings);
                for (const auto& warning : warnings)
                {
                    Log.warn([library, warning] { return library + ": " + warning; });
                }
                described.insert(
                    described.end(), std::make_move_iterator(read.begin()), std::make_move_iterator(read.end())
                );
            }

            std::vector<MeshMaterial> materials;
            materials.reserve(model.materials.size());
            for (const auto& name : model.materials)
            {
                const auto found = std::ranges::find(described, name, &MeshMaterial::name);
                if (found != described.end())
                {
                    materials.push_back(*found);
                    continue;
                }
                Log.warn([fn = filename, name] { return fn + ": no library describes its material " + name; });
                materials.emplace_back().name = name;
            }
            return materials;
        }
    }

    std::unique_ptr<Mesh> Mesh::loadFromObjFile(
        const std::string& filename, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        std::string fileContent;
        if (!readMeshFileContent(filename, fileContent))
        {
            Log.error([fn = filename] { return "Failed to open " + fn; });
            return mesh;
        }
        Log.info([sz = fileContent.size(), fn = filename]
        {
            return "Loaded " + std::to_string(sz) + " bytes from file " + fn;
        });

        ObjModel model;
        std::string error;
        if (!parseOBJ(fileContent, model, error))
        {
            Log.error([fn = filename, error] { return "File " + fn + " is not a mesh's OBJ-file: " + error; });
            return mesh;
        }
        fileContent = std::string();
        auto described = model.materials.empty() ? std::vector<MeshMaterial>{} : loadObjMaterials(filename, model);
        mesh->setUpModel(filename, model, std::move(described));
        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::loadFromGltfFile(
        const std::string& filename, const std::string& name,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        GltfModel model;
        std::string error;
        if (!loadGltf(filename, name, model, error))
        {
            Log.error([fn = filename, error] { return "File " + fn + " is not a mesh's glTF file: " + error; });
            return mesh;
        }
        for (const auto& warning : model.warnings)
        {
            Log.warn([fn = filename, warning] { return fn + ": " + warning; });
        }
        mesh->setUpModel(filename, model.mesh, std::move(model.materials), std::move(model.tangents));
        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::buildTreeMesh(
        TreeFacets facets, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        mesh->vertices = std::move(facets.vertices);
        mesh->facetIndices = std::move(facets.indices);
        const auto facetCount = mesh->facetIndices.size();
        std::vector<std::uint32_t> kept;
        mesh->setupMesh(false, &kept, false);
        // (a branch or a leaf may be too small for its facets to have an area in floating point)
        const auto keptUpTo = [&kept](const ASizeT facet)
        {
            return static_cast<ASizeT>(
                std::ranges::lower_bound(kept, static_cast<std::uint32_t>(facet)) - kept.begin()
            );
        };
        const auto bark = keptUpTo(facets.barkFacets);
        const auto wood = keptUpTo(facets.barkFacets + facets.woodFacets);
        const auto earth = keptUpTo(facets.barkFacets + facets.woodFacets + facets.earthFacets);
        const auto fungi =
            keptUpTo(facets.barkFacets + facets.woodFacets + facets.earthFacets + facets.fungusFacets);
        const auto dead = keptUpTo(facetCount - facets.deadLeafFacets);
        if (kept.size() != facetCount)
        {
            for (auto index = Zero<ASizeT>(); index < kept.size(); ++index)
            {
                facets.texCoords[index] = facets.texCoords[kept[index]];
            }
            facets.texCoords.resize(kept.size());
        }
        mesh->setSurfaces(facets.texCoords);
        if (bark < kept.size())
        {
            mesh->facetMaterials.assign(kept.size(), Zero<UInt_32>());
            const auto cover = [&mesh](const ASizeT from, const ASizeT to, MeshMaterial material)
            {
                if (to > from)
                {
                    mesh->materials.push_back(std::move(material));
                    std::fill(
                        mesh->facetMaterials.begin() + static_cast<std::ptrdiff_t>(from),
                        mesh->facetMaterials.begin() + static_cast<std::ptrdiff_t>(to),
                        static_cast<UInt_32>(mesh->materials.size())
                    );
                }
            };
            cover(bark, wood, matte(
                TreeWoodMaterial, mix(colorOf(0.48, 0.32, 0.17), colorOf(0.17, 0.155, 0.14), Float3(facets.weathered))
            ));
            cover(wood, earth, bareEarth());
            cover(earth, fungi, matte(TreeFungiMaterial, colorOf(0.34, 0.2, 0.1)));
            cover(fungi, dead, matte(TreeLeavesMaterial, colorOf(0.07, 0.13, 0.03), 0.4));
            cover(dead, kept.size(), matte(TreeDeadLeavesMaterial, colorOf(0.17, 0.075, 0.025), 0.2));
        }
        return mesh;
    }

    std::unique_ptr<Mesh> Mesh::buildPartMesh(
        const std::span<const Facet> facets, const bool ofSolid,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    )
    {
        auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
        mesh->vertices.reserve(3 * facets.size());
        mesh->facetIndices.reserve(facets.size());
        for (const auto& facet : facets)
        {
            const auto first = static_cast<UInt>(mesh->vertices.size());
            mesh->vertices.insert(mesh->vertices.end(), {oneW(facet.v0), oneW(facet.v1), oneW(facet.v2)});
            mesh->facetIndices.push_back(UInt3{first, first + 1, first + 2});
        }
        mesh->setupMesh(false);
        mesh->setSurfaces(std::vector<FacetTexCoords4>(mesh->facetIndices.size()));
        mesh->partOfSolid = ofSolid;
        return mesh;
    }

    void Mesh::setUpModel(
        const std::string& filename, const ObjModel& model, std::vector<MeshMaterial> described,
        std::vector<Facet> fileTangents
    )
    {
        // What the file tells per facet, as far as it does
        const auto facetCount = model.facets.size();
        std::vector<FacetTexCoords4> fileTexCoords(facetCount);
        std::vector<FacetNormals> fileNormals(facetCount);
        std::vector<bool> hasTexCoords(facetCount);
        std::vector<bool> hasNormals(facetCount);

        // The mesh's vertices: a position's one for the facets with normals of the file, one per smoothing group for
        // those without (their normals are smoothed over the facets that share a vertex), and one per corner without
        // either (flat)
        std::unordered_map<std::uint64_t, UInt> sharedVertices;
        const auto vertexOf = [this, &model, &sharedVertices](const UInt position, const std::uint64_t group)
        {
            assert(position <= std::numeric_limits<std::uint32_t>::max());
            const auto [entry, added] = sharedVertices.try_emplace(
                group << 32 | static_cast<std::uint64_t>(position), static_cast<UInt>(vertices.size())
            );
            if (added)
            {
                vertices.push_back(model.positions[position]);
            }
            return entry->second;
        };
        constexpr auto None = ObjFacet::None;

        facetIndices.resize(facetCount);
        for (auto index = Zero<ASizeT>(); index < facetCount; ++index)
        {
            auto facet = model.facets[index];
            auto withNormals = facet.normals[0] != None && facet.normals[1] != None && facet.normals[2] != None;
            if (withNormals)
            {
                const auto& n0 = model.normals[facet.normals[0]];
                const auto& n1 = model.normals[facet.normals[1]];
                const auto& n2 = model.normals[facet.normals[2]];
                // a normal without a length tells nothing, nor does one that is no number or whose square isn't
                const Float4 squares{dot3(n0, n0), dot3(n1, n1), dot3(n2, n2), One<Float>()};
                withNormals = allTrue(
                    (squares > Zero<Float4>()) & (squares <= Float4(std::numeric_limits<Float>::max()))
                );
                if (withNormals)
                {
                    const auto& p0 = model.positions[facet.positions[0]];
                    const auto flat =
                        cross3(model.positions[facet.positions[1]] - p0, model.positions[facet.positions[2]] - p0);
                    if (dot3(flat, normalize3(n0) + normalize3(n1) + normalize3(n2)) < Zero<Float>())
                    {
                        std::swap(facet.positions[1], facet.positions[2]);
                        std::swap(facet.texCoords[1], facet.texCoords[2]);
                        std::swap(facet.normals[1], facet.normals[2]);
                        if (!fileTangents.empty())
                        {
                            std::swap(fileTangents[index].v1, fileTangents[index].v2);
                        }
                    }
                    fileNormals[index] = FacetNormals{
                        normalize3(model.normals[facet.normals[0]]), normalize3(model.normals[facet.normals[1]]),
                        normalize3(model.normals[facet.normals[2]])
                    };
                }
            }
            hasNormals[index] = withNormals;

            if (facet.texCoords[0] != None && facet.texCoords[1] != None && facet.texCoords[2] != None)
            {
                hasTexCoords[index] = true;
                fileTexCoords[index] = FacetTexCoords4{
                    model.texCoords[facet.texCoords[0]], model.texCoords[facet.texCoords[1]],
                    model.texCoords[facet.texCoords[2]]
                };
            }

            if (withNormals || facet.smoothingGroup != Zero<UInt_32>())
            {
                const auto group = withNormals ? std::uint64_t{0} : std::uint64_t{facet.smoothingGroup};
                facetIndices[index] = UInt3{
                    vertexOf(facet.positions[0], group), vertexOf(facet.positions[1], group),
                    vertexOf(facet.positions[2], group)
                };
            }
            else
            {
                const auto first = static_cast<UInt>(vertices.size());
                for (const auto position : facet.positions)
                {
                    vertices.push_back(model.positions[position]);
                }
                facetIndices[index] = UInt3{first, first + One<UInt>(), first + Two<UInt>()};
            }
        }
        sharedVertices = {};
        const auto verticesCount = vertices.size();

        std::vector<std::uint32_t> kept;
        setupMesh(true, &kept);
        std::vector<FacetTexCoords4> texCoords;
        computeTexCoordsSpherical(vertices, facetIndices, texCoords);
        std::vector<UInt_32> materialNumbers(kept.size());
        auto anyMaterial = false;
        for (auto index = Zero<ASizeT>(); index < kept.size(); ++index)
        {
            const auto source = static_cast<ASizeT>(kept[index]);
            if (hasTexCoords[source])
            {
                texCoords[index] = fileTexCoords[source];
            }
            if (hasNormals[source])
            {
                smoothNormals[index] = fileNormals[source];
            }
            materialNumbers[index] = model.facets[source].material;
            anyMaterial = anyMaterial || materialNumbers[index] != Zero<UInt_32>();
        }
        setSurfaces(texCoords);
        if (anyMaterial)
        {
            facetMaterials = std::move(materialNumbers);
            materials = std::move(described);
        }
        if (!fileTangents.empty())
        {
            // the computed ones for the facets without
            tangents = computeTangents(vertices, facetIndices, surfaces);
            for (auto index = Zero<ASizeT>(); index < kept.size(); ++index)
            {
                const auto& given = fileTangents[kept[index]];
                if (hasNormals[kept[index]] && w(given.v0) != Zero<Float>())
                {
                    tangents[index] = FacetTangents(given.v0, given.v1, given.v2, w(given.v0));
                }
            }
        }

        Log.info([fn = filename, vc = verticesCount, fc = facetCount, mc = materials.size()]
        {
            return "loaded " + fn + ": " + std::to_string(vc) + " vertices, " + std::to_string(fc) + " faces, "
                + std::to_string(mc) + " materials";
        });
    }

    void Mesh::setTreeBalancer(std::unique_ptr<const KDTreeBalancer> newBalancer)
    {
        this->balancer = std::move(newBalancer);
        graph.reset();
        Log.info([n = facetIndices.size()]
        {
            return "Building culling tree for mesh (" + std::to_string(n) + " faces) ...";
        });
        computeNodes(vertices, facetIndices, facetSource, facetNodes);
        if (planeNormals.empty())
        {
            computePlanes(vertices, facetIndices, planeNormals);
        }
        buildGraph();
        releasePlanes();
        Log.info([] { return "done"; });
    }

    const std::vector<Float4>& Mesh::getVertices() const noexcept
    {
        return vertices;
    }

    std::vector<Facet> Mesh::getFacets() const
    {
        std::vector<Facet> facets;
        computeFacets(vertices, facetIndices, facets);
        return facets;
    }

    std::vector<Facet> Mesh::getCoveredFacets(const UInt_32 material) const
    {
        // (a material beyond the mesh's own has no cutout)
        if (!getCutout(material))
        {
            std::vector<Facet> named;
            for (auto index = Zero<ASizeT>(); index < facetIndices.size(); ++index)
            {
                if ((facetMaterials.empty() ? Zero<UInt_32>() : facetMaterials[index]) == material)
                {
                    named.push_back(corners(index));
                }
            }
            return named;
        }
        return coveredFacets([this, material](const ASizeT index) { return facetMaterials[index] == material; });
    }

    std::vector<Facet> Mesh::getCoveredFacets() const
    {
        return cutouts.empty() ? getFacets() : coveredFacets([](ASizeT) { return true; });
    }

    template <typename Taken>
    std::vector<Facet> Mesh::coveredFacets(const Taken& taken) const
    {
        const auto facets = getFacets();
        // the outlines by parts of about this share of the mesh's area
        constexpr auto LeastShare = static_cast<Float>(1.0 / 16384);
        const auto areaOf = [](const Facet& facet)
        {
            return Half<Float>() * length3(cross3(facet.v1 - facet.v0, facet.v2 - facet.v0));
        };
        auto area = Zero<Float>();
        for (const auto& facet : facets)
        {
            area += areaOf(facet);
        }
        std::vector<Facet> covered;
        covered.reserve(facets.size());
        for (auto index = Zero<ASizeT>(); index < facets.size(); ++index)
        {
            if (!taken(index))
            {
                continue;
            }
            const auto* const mask = cutouts[facetMaterials[index]].get();
            if (!mask)
            {
                covered.push_back(facets[index]);
                continue;
            }
            const auto& surface = surfaces[index];
            const auto texCoords = FacetTexCoords4{
                texCoordsAt(surface, Zero<Float4>(), Zero<Float4>()),
                texCoordsAt(surface, One<Float4>(), Zero<Float4>()), texCoordsAt(surface, Zero<Float4>(), One<Float4>())
            };
            addCoveredParts(facets[index], texCoords, *mask, LeastShare * area, covered);
        }
        return covered;
    }

    Facet Mesh::corners(const ASizeT facet) const noexcept
    {
        return facetCorners(vertices, facetIndices[facet]);
    }

    ASizeT Mesh::facetOfEntry(const ASizeT entry) const noexcept
    {
        // the mesh's own nodes, one after the other
        assert(dynamic_cast<const MeshGeometryNode*>(graph->leafGeometry[entry]));
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        return static_cast<ASizeT>(static_cast<const MeshGeometryNode*>(graph->leafGeometry[entry]) - facetNodes.data());
    }

    const std::vector<MeshMaterial>& Mesh::getMaterials() const noexcept
    {
        return materials;
    }

    bool Mesh::deform(const std::span<const Float4> positions)
    {
        assert(positions.size() == vertices.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(vertices.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            vertices[index] = replaceW(positions[index], One<Float>());
        }
        bounding = computeBounding(vertices);
        computeNormals(
            vertices, facetIndices, vertexNormals, flatNormals, smoothNormals, planeNormals, weightedNormals,
            &surfaces
        );
        // a file's own tangents turned with the facets no more: the normals are computed ones too
        tangents = normalMaps.empty() ? std::vector<FacetTangents>()
                                      : computeTangents(vertices, facetIndices, surfaces);

        if (!graph)
        {
            return true;
        }
        // each facet in one leaf
        if (graph->leafGeometry.size() == facetNodes.size() && refits < MaxRefits)
        {
            graph->refit();
            ++refits;
            const auto cost = graphCost();
            if (cost <= RebuildCostRatio * builtCost)
            {
                packLeafFacets();
                return true;
            }
            Log.info([r = cost / builtCost]
            {
                return "Building the KD-tree anew: its SAH cost is " + std::to_string(r) + " times the last build's";
            });
        }
        buildGraph();
        return false;
    }

    void Mesh::buildGraph()
    {
        // the list of the nodes for the build, and for a mesh that tests facet by facet; the tree has its own
        listNodes(facetNodes, nodes);
        graph = balancer ? balancer->build(nodes) : nullptr;
        builtCost = graph ? graphCost() : Zero<Float>();
        refits = Zero<ASizeT>();
        if (graph && traverser)
        {
            nodes = PGeometryNodeList();
        }
        packLeafFacets();
    }

    Float Mesh::graphCost() const
    {
        // without an extent, a tree costs nothing
        return graph->cost(KDTreeBalancer::buildParameters(facetNodes.size()))
            / std::max(surfaceArea(graph->rootBounding), std::numeric_limits<Float>::min());
    }

    void Mesh::packLeafFacets()
    {
        const auto entries = graph ? graph->leafGeometry.size() : Zero<ASizeT>();
        const auto blockCount = static_cast<int>((entries + BlockWidth - 1) / BlockWidth);
        leafPlaneNormalBlocks.resize(static_cast<ASizeT>(blockCount));

#pragma omp parallel for
        for (auto b = int{0}; b < blockCount; b++)
        {
            const auto first = static_cast<ASizeT>(b) * BlockWidth;
            // the lanes past the last entry stay zero
            std::array<Float4, BlockWidth> v0, v1, v2;
            v0.fill(Zero<Float4>());
            v1.fill(Zero<Float4>());
            v2.fill(Zero<Float4>());
            for (auto lane = ASizeT{0}; lane < std::min(BlockWidth, entries - first); ++lane)
            {
                const auto& normals = planeNormals[facetOfEntry(first + lane)];
                v0[lane] = normals.v0;
                v1[lane] = normals.v1;
                v2[lane] = normals.v2;
            }
            leafPlaneNormalBlocks[static_cast<ASizeT>(b)] = FacetNormalsBlock{toLanes(v0), toLanes(v1), toLanes(v2)};
        }
    }

    const KDTreeRoot* Mesh::getGraph() const noexcept
    {
        return graph.get();
    }

    namespace
    {
        template <typename Elements>
        [[nodiscard]] ASizeT bytesOf(const Elements& elements) noexcept
        {
            return elements.size() * sizeof(typename Elements::value_type);
        }
    }

    MeshMemory Mesh::getMemory() const noexcept
    {
        MeshMemory memory;
        memory.vertices = bytesOf(vertices);
        memory.facets = bytesOf(facetIndices);
        memory.hits = bytesOf(surfaces) + bytesOf(facetMaterials) + bytesOf(tangents);
        memory.planes = bytesOf(planeNormals);
        memory.leaves = bytesOf(leafPlaneNormalBlocks);
        memory.nodes = bytesOf(facetNodes) + bytesOf(nodes);
        memory.tree = graph
                          ? bytesOf(graph->childBoundings) + bytesOf(graph->childLinks) + bytesOf(graph->leaves)
                          + bytesOf(graph->leafGeometry) + bytesOf(graph->wideNodes)
                          : Zero<ASizeT>();
        memory.deformation =
            bytesOf(vertexNormals) + bytesOf(flatNormals) + bytesOf(smoothNormals) + bytesOf(weightedNormals);
        return memory;
    }

    void Mesh::clear() noexcept
    {
        graph.reset();

        nodes.clear();
        facetNodes.clear();

        vertices.clear();
        vertexNormals.clear();

        facetIndices.clear();
        surfaces.clear();
        flatNormals.clear();
        smoothNormals.clear();
        facetMaterials.clear();
        materials.clear();
        cutouts.clear();
        normalMaps.clear();
        tangents.clear();
        planeNormals.clear();
        leafPlaneNormalBlocks.clear();
        weightedNormals.clear();
        closed = false;
    }

    void Mesh::setupMesh(
        const bool standardize, std::vector<std::uint32_t>* const keptFacets, const std::optional<bool> closedByDesign
    )
    {
        bounding = standardize ? computeStandardMesh(vertices) : computeBounding(vertices);
        const auto removed = removeDegenerateFacets(vertices, facetIndices, keptFacets);
        if (removed > Zero<ASizeT>())
        {
            Log.warn([removed] { return "Removed " + std::to_string(removed) + " facets without area"; });
        }
        computeNormals(
            vertices, facetIndices, vertexNormals, flatNormals, smoothNormals, planeNormals, weightedNormals
        );
        closed = closedByDesign && removed == Zero<ASizeT>() ? *closedByDesign
                                                             : isClosedSurface(vertices, facetIndices);
        computeNodes(vertices, facetIndices, facetSource, facetNodes);
        buildGraph();
    }

    void Mesh::setSurfaces(const std::vector<FacetTexCoords4>& texCoords)
    {
        assert(texCoords.size() == facetIndices.size());
        surfaces.resize(facetIndices.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(surfaces.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            surfaces[index] = FacetSurface(smoothNormals[index], texCoords[index], planeNormals[index].v0);
        }

        // most meshes don't deform
        vertexNormals = std::vector<Float4>();
        flatNormals = std::vector<Float4>();
        smoothNormals = std::vector<FacetNormals>();
        weightedNormals = std::vector<FacetNormals>();
        releasePlanes();
    }

    void Mesh::releasePlanes() noexcept
    {
        if (graph && traverser && weightedNormals.empty())
        {
            planeNormals = std::vector<FacetNormals>();
        }
    }
}
