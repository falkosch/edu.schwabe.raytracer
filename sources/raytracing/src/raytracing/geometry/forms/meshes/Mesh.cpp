#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"
#include "raytracing/geometry/forms/meshes/facets.h"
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
#include <sstream>
#include <string>

static const auto Log = logging::scope("Mesh");

namespace raytracer
{
  Mesh::Mesh() noexcept
    : bounding(), vertices(), vertexNormals(), facetIndices(), facets(), texCoords(), flatNormals(), smoothNormals(),
      planeNormals(), facetEdges(), leafPlaneNormalBlocks(), leafFacetIndices(), nodes(), graph(), weightedNormals(),
      traverser(), balancer()
  {
  }

  Mesh::Mesh(
    std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
    std::unique_ptr<const KDTreeBalancer> balancer
  ) noexcept
    : bounding(), vertices(), vertexNormals(), facetIndices(), facets(), texCoords(), flatNormals(), smoothNormals(),
      planeNormals(), facetEdges(), leafPlaneNormalBlocks(), leafFacetIndices(), nodes(), graph(), weightedNormals(),
      traverser(std::move(traverser)), balancer(std::move(balancer))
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
    return static_cast<ASizeT>(facets.size());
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
    return findAnyIntersection(nodes, rayCast, originIntersection, intersectionOut);
  }

  namespace
  {
    constexpr auto NoLeafOffset = std::numeric_limits<ASizeT>::max();
    constexpr auto NoEntry = std::numeric_limits<ASizeT>::max();
    constexpr ASizeT BlockWidth{FacetLanes::SIZE};

    // Offset of geometryNodes in graph->leafGeometry, or NoLeafOffset if the span lies elsewhere (e.g. the node list of
    // a mesh without KD-tree).
    [[nodiscard]] ASizeT leafOffsetOf(const KDTreeRoot* const graph, const GeometryNodeSpan geometryNodes) noexcept
    {
      if (!graph)
      {
        return NoLeafOffset;
      }
      const auto* const begin = graph->leafGeometry.data();
      const auto* const end = begin + graph->leafGeometry.size();
      const auto less = std::less<GeometryNode* const*>();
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
        FacetLanes{lower.soaX, upper.soaX}, FacetLanes{lower.soaY, upper.soaY}, FacetLanes{lower.soaZ, upper.soaZ},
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

    // planeNormals.v0 is the facet's unnormalized flat normal (flatNormals = normalize3(planeNormals.v0)), so its
    // determinant has the flat normal's sign
    [[nodiscard]] bool culled(const FacetNormals& planeNormals, const RayCast& rayCast) noexcept
    {
      const auto frontfaced = isNegative(dot3v(planeNormals.v0, rayCast.ray.direction));
      const auto culledBack = (!frontfaced) & backfaceCulled(rayCast);
      const auto culledFront = (!!frontfaced) & frontfaceCulled(rayCast);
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

    // Nearest hit among the entries [begin, end): returns { u, v, distance } and sets nearestEntry, or returns
    // maxDistance. Hits are taken in entry order against the nearest hit so far, as in the single-facet loop.
    Float4 nearestHitInBlocks(
      const std::vector<FacetNormalsBlock>& blocks, const ASizeT begin, const ASizeT end, const ASizeT originEntry,
      const RayCast& rayCast, ASizeT& nearestEntry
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
        // the distances of the block's lanes in one division; the nearest of the hit lanes, the first of equal ones
        alignas(YMM_ALIGNMENT) Float distances[BlockWidth];
        store(test.detT / test.determinant, distances);
        auto nearestDistance = z(nearestTexCoordsAndDistance);
        auto nearestLane = -1;
        for (auto hits = test.hits; hits != 0; hits &= hits - 1)
        {
          const auto lane = std::countr_zero(hits);
          if (distances[lane] < nearestDistance)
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
    Float4 anyHitInBlocks(
      const std::vector<FacetNormalsBlock>& blocks, const ASizeT begin, const ASizeT end, const ASizeT originEntry,
      const RayCast& rayCast, ASizeT& hitEntry
    ) noexcept
    {
      const auto ray = FacetBlockRay(rayCast.ray);
      const auto cullBack = backfaceCulled(rayCast);
      const auto cullFront = frontfaceCulled(rayCast);

      const auto maxDistance = Float4(rayCast.maxDistance);
      for (auto first = begin / BlockWidth * BlockWidth; first < end; first += BlockWidth)
      {
        const auto test = intersectionsHavel(
          blocks[first / BlockWidth], ray, FacetLanes{rayCast.maxDistance},
          candidateLanes(first, begin, end, originEntry), cullBack, cullFront
        );
        for (auto hits = test.hits; hits != 0; hits &= hits - 1)
        {
          const auto lane = std::countr_zero(hits);
          const auto facetTexCoordsAndDistance = texCoordsAndDistance(test, lane);

          // check whether the distance in t is nearer than the distance in preserved d
          if (z(facetTexCoordsAndDistance < maxDistance))
          {
            hitEntry = first + static_cast<ASizeT>(lane);
            return facetTexCoordsAndDistance;
          }
        }
      }
      return maxDistance;
    }

    // The single-facet loop over a node list that isn't a leaf of the KD-tree.
    Float4 nearestHitInNodes(
      const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* const originIntersection,
      const std::vector<FacetNormals>& planeNormals, ASizeT& nearestIndex
    ) noexcept
    {
      auto nearestTexCoordsAndDistance = Float4{rayCast.maxDistance};
      for (const auto node : geometryNodes)
      {
        // avoid self-occlusion
        if (originIntersection && originIntersection->node == node)
        {
          continue;
        }

        const auto index = static_cast<const MeshGeometryNode*>(node)->index;
        if (culled(planeNormals[index], rayCast))
        {
          continue;
        }

        // auto facetTexCoordsAndDistance =
        //     nearestIntersectionMoeller(facets[index].v0, facetEdges[index], rayCast.ray,
        //     nearestTexCoordsAndDistance);
        const auto facetTexCoordsAndDistance =
          nearestIntersectionHavel(planeNormals[index], rayCast, zzzz(nearestTexCoordsAndDistance));
        if (z(facetTexCoordsAndDistance < nearestTexCoordsAndDistance))
        {
          nearestTexCoordsAndDistance = facetTexCoordsAndDistance;
          nearestIndex = index;
        }
      }
      return nearestTexCoordsAndDistance;
    }

    // Like nearestHitInNodes, but stops at the first hit.
    Float4 anyHitInNodes(
      const GeometryNodeSpan geometryNodes, const RayCast& rayCast, const FacetIntersection* const originIntersection,
      const std::vector<FacetNormals>& planeNormals, ASizeT& hitIndex
    ) noexcept
    {
      const auto maxDistance = Float4(rayCast.maxDistance);
      for (const auto node : geometryNodes)
      {
        // avoid self-occlusion
        if (originIntersection && originIntersection->node == node)
        {
          continue;
        }

        const auto index = static_cast<const MeshGeometryNode*>(node)->index;
        if (culled(planeNormals[index], rayCast))
        {
          continue;
        }

        // auto facetTexCoordsAndDistance =
        //     nearestIntersectionMoeller(facets[index].v0, facetEdges[index], rayCast.ray, maxDistance);
        const auto facetTexCoordsAndDistance =
          nearestIntersectionHavel(planeNormals[index], rayCast, zzzz(maxDistance));

        // check whether the distance in t is nearer than the distance in preserved d
        if (z(facetTexCoordsAndDistance < maxDistance))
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

    ASizeT nearestIndex{0};
    Float4 nearestTexCoordsAndDistance;
    if (const auto offset = leafOffsetOf(graph.get(), geometryNodes); offset != NoLeafOffset)
    {
      auto nearestEntry = NoEntry;
      nearestTexCoordsAndDistance = nearestHitInBlocks(
        leafPlaneNormalBlocks, offset, offset + geometryNodes.size(),
        originEntryOf(geometryNodes, offset, originIntersection), rayCast, nearestEntry
      );
      if (nearestEntry != NoEntry)
      {
        nearestIndex = leafFacetIndices[nearestEntry];
      }
    }
    else
    {
      nearestTexCoordsAndDistance =
        nearestHitInNodes(geometryNodes, rayCast, originIntersection, planeNormals, nearestIndex);
    }

    return computeFacetIntersection(
      nearestIndex, nearestTexCoordsAndDistance, rayCast, texCoords, flatNormals, smoothNormals, nodes,
      intersectionOut
    );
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

    ASizeT hitIndex{0};
    Float4 hitTexCoordsAndDistance;
    if (const auto offset = leafOffsetOf(graph.get(), geometryNodes); offset != NoLeafOffset)
    {
      auto hitEntry = NoEntry;
      hitTexCoordsAndDistance = anyHitInBlocks(
        leafPlaneNormalBlocks, offset, offset + geometryNodes.size(),
        originEntryOf(geometryNodes, offset, originIntersection), rayCast, hitEntry
      );
      if (hitEntry != NoEntry)
      {
        hitIndex = leafFacetIndices[hitEntry];
      }
    }
    else
    {
      hitTexCoordsAndDistance = anyHitInNodes(geometryNodes, rayCast, originIntersection, planeNormals, hitIndex);
    }

    return computeFacetIntersection(
      hitIndex, hitTexCoordsAndDistance, rayCast, texCoords, flatNormals, smoothNormals, nodes, intersectionOut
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
    computeTexCoordsOrtho(
        mesh->facetIndices, mesh->facets, Float4{One<Float>(), One<Float>(), Zero<Float>(), static_cast<Float>(0.25)},
        Float4{Zero<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.25)}, mesh->texCoords
    );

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
    computeTexCoordsOrtho(
        mesh->facetIndices, mesh->facets, Float4{One<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
        Float4{Zero<Float>(), One<Float>(), Zero<Float>(), Half<Float>()}, mesh->texCoords
    );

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
    computeTexCoordsOrtho(
        mesh->facetIndices, mesh->facets, Float4{One<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
        Float4{Zero<Float>(), One<Float>(), Zero<Float>(), Half<Float>()}, mesh->texCoords
    );

    return mesh;
  }

  [[nodiscard]] bool readMeshFileContent(std::ifstream file, std::string& stringOut)
  {
    if (file.is_open())
    {
      stringOut = std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
      file.close();
      return true;
    }
    return false;
  }

  void readNextNonEmptyLineInOFF(std::istringstream& fileStream, std::string& line)
  {
    line = "";
    while (line.empty())
    {
      std::getline(fileStream, line);
    }
  }

  [[nodiscard]] bool readAndCheckHeaderInOFF(std::istringstream& fileStream, std::string& line)
  {
    while (std::getline(fileStream, line))
    {
      if (line == "OFF" || line == "OFF\r")
      {
        return true;
      }
    }
    return false;
  }

  std::unique_ptr<Mesh> Mesh::buildLoftMesh(
    std::vector<Float2> bottom, std::vector<Float2> top,
    std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
    std::unique_ptr<const KDTreeBalancer> balancer, const std::function<Float4(const Float2&)>& topPlacement,
    const std::vector<std::array<Float4, 8>>& slabs
  )
  {
    assert(bottom.size() >= 3 && top.size() >= 3);
    // 8 points of an outline from the first (x and z in the lanes' x and y) and the 8 points after them, zeros past its
    // end
    const auto outlineLanes = [](const std::vector<Float2>& outline, const ASizeT first, Float3x8& points,
                                 Float3x8& nexts)
    {
      const auto count = outline.size();
      Float3 at[Float8::SIZE];
      Float3 after[Float8::SIZE];
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
      {
        const auto index = first + lane;
        at[lane] = convert<Float3>(select(index < count, convert<Float4>(outline[index % count]), Zero<Float4>()));
        after[lane] =
            convert<Float3>(select(index < count, convert<Float4>(outline[(index + 1) % count]), Zero<Float4>()));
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
        std::reverse(outline.begin(), outline.end());
      }
    };
    counterclockwise(bottom);
    counterclockwise(top);

    // the angles of the edges' outward normals (each edge's direction turned clockwise: (z, -x)), relative to the
    // bottom's first edge's in [0, 2 pi), 8 edges at a time
    const auto normalAngles = [&outlineLanes](const std::vector<Float2>& outline)
    {
      const auto count = outline.size();
      std::vector<Float> angles(count);
      for (auto first = Zero<ASizeT>(); first < count; first += Float8::SIZE)
      {
        Float3x8 points, nexts;
        outlineLanes(outline, first, points, nexts);
        alignas(YMM_ALIGNMENT) Float blockAngles[Float8::SIZE];
        // the angle of the point (x, z) lane-wise
        store(vectorization::atan2(nexts.soaY - points.soaY, points.soaX - nexts.soaX), blockAngles);
        std::copy_n(blockAngles, std::min(Float8::SIZE, count - first), angles.begin() + static_cast<std::ptrdiff_t>(first));
      }
      return angles;
    };
    auto bottomAngles = normalAngles(bottom);
    auto topAngles = normalAngles(top);
    const auto firstAngle = bottomAngles[0];
    const auto toRelative = [firstAngle](std::vector<Float>& angles)
    {
      const auto fullTurn = Float8(Two<Float>() * Pi<Float>());
      for (auto first = Zero<ASizeT>(); first < angles.size(); first += Float8::SIZE)
      {
        alignas(YMM_ALIGNMENT) Float block[Float8::SIZE] = {};
        const auto lanes = std::min(Float8::SIZE, angles.size() - first);
        std::copy_n(angles.begin() + static_cast<std::ptrdiff_t>(first), lanes, block);
        const auto relative = Float8(block) - Float8(firstAngle);
        store(select(relative < Zero<Float8>(), relative + fullTurn, relative), block);
        std::copy_n(block, lanes, angles.begin() + static_cast<std::ptrdiff_t>(first));
      }
    };
    toRelative(bottomAngles);
    toRelative(topAngles);
    // the first edge's own angle is 0, whatever the rounding
    bottomAngles[0] = Zero<Float>();

    auto mesh = std::make_unique<Mesh>(std::move(traverser), std::move(balancer));
    const auto bottomCount = bottom.size();
    const auto topCount = top.size();
    // the side's points (the bottom's, then the top's), then the caps' own
    // an outline's point (x, z) at the height
    const auto pointAt = [](const Float2& point, const Float height)
    {
      return swizzle<0, 2, 1, 3>(convert<Float4>(point)) + Float4(Zero<Float>(), height, Zero<Float>(), One<Float>());
    };
    for (const auto& point : bottom)
    {
      mesh->vertices.push_back(pointAt(point, NegativeOne<Float>()));
    }
    const auto topAt = [&](const Float2& point)
    {
      return topPlacement ? convert<Float4>(convert<Float3>(topPlacement(point)), One<Float>())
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

    // the top's edge with the smallest relative angle starts at its point farthest out along the bottom's first edge's
    // normal; from there, the edges of both outlines in the order of their normals' angles: each edge with the current
    // point of the other outline is a facet of the hull
    auto firstTopEdge = Zero<ASizeT>();
    for (auto edge = One<ASizeT>(); edge < topCount; ++edge)
    {
      if (topAngles[edge] < topAngles[firstTopEdge])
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
        || (i < bottomCount && bottomAngles[i] <= topAngles[(firstTopEdge + j) % topCount]);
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
      const auto normal = cross3(v1 - v0, v2 - v0);
      if (dot3(normal, (v0 + v1 + v2) / static_cast<Float>(3) - inside) < Zero<Float>())
      {
        indices = UInt3(x(indices), z(indices), y(indices));
      }
    }

    // the slabs' six faces, each with points of its own, two triangles counterclockwise seen from outside: away from the
    // slab's center
    constexpr std::array<std::array<ASizeT, 4>, 6> SlabFaces{{
      {0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}
    }};
    for (const auto& slab : slabs)
    {
      auto center = Zero<Float4>();
      for (const auto& corner : slab)
      {
        center += corner;
      }
      center = center / static_cast<Float>(slab.size());
      for (const auto& face : SlabFaces)
      {
        const auto first = static_cast<UInt_32>(mesh->vertices.size());
        for (const auto corner : face)
        {
          mesh->vertices.push_back(convert<Float4>(convert<Float3>(slab[corner]), One<Float>()));
        }
        const auto normal = cross3(slab[face[1]] - slab[face[0]], slab[face[2]] - slab[face[0]]);
        const auto outward = dot3(normal, slab[face[0]] - center) >= Zero<Float>();
        mesh->facetIndices.push_back(outward ? UInt3(first, first + 1, first + 2) : UInt3(first, first + 2, first + 1));
        mesh->facetIndices.push_back(outward ? UInt3(first, first + 2, first + 3) : UInt3(first, first + 3, first + 2));
      }
    }

    mesh->setupMesh(false);
    computeTexCoordsOrtho(
        mesh->facetIndices, mesh->facets, Float4{Half<Float>(), Zero<Float>(), Zero<Float>(), Half<Float>()},
        Float4{Zero<Float>(), Zero<Float>(), -Half<Float>(), Half<Float>()}, mesh->texCoords
    );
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
    if (!readMeshFileContent(std::ifstream{filename}, fileContent))
    {
      Log.error([fn = filename] { return "Failed to open " + fn; });
      return mesh;
    }
    Log.info([sz = fileContent.size(), fn = filename]
    {
      return "Loaded " + std::to_string(sz) + " bytes from file " + fn;
    });

    std::istringstream fileStream{fileContent};
    std::string line;
    if (!readAndCheckHeaderInOFF(fileStream, line))
    {
      Log.error([fn = filename] { return "File " + fn + " is not an OFF-file"; });
      return mesh;
    }

    readNextNonEmptyLineInOFF(fileStream, line);

    // read the number of vertices and faces
    ASizeT verticesCount, facetsCount;
    std::istringstream{line} >> verticesCount >> facetsCount;
    assert(verticesCount > 0);
    assert(facetsCount > 0);

    // read vertices
    mesh->vertices.resize(verticesCount);
    for (ASizeT i{0}; i < verticesCount; i++)
    {
      readNextNonEmptyLineInOFF(fileStream, line);

      Float x, y, z;
      std::istringstream{line} >> x >> y >> z;
      mesh->vertices[i] = Float4{x, y, z, One<Float>()};
    }

    // read faces
    mesh->facetIndices.resize(facetsCount);
    for (ASizeT i{0}; i < facetsCount; i++)
    {
      readNextNonEmptyLineInOFF(fileStream, line);

      std::istringstream lineStream{line};

      ASizeT faceVerticesCount;
      lineStream >> faceVerticesCount;
      if (faceVerticesCount != 3)
      {
        Log.error([fn = filename] { return fn + " is corrupted!"; });
        return mesh;
      }

      UInt v1, v2, v3;
      lineStream >> v1 >> v2 >> v3;
      if (flipNormals)
      {
        mesh->facetIndices[i] = UInt3{v1, v3, v2};
      }
      else
      {
        mesh->facetIndices[i] = UInt3{v1, v2, v3};
      }
    }

    mesh->setupMesh();
    computeTexCoordsSpherical(mesh->facetIndices, mesh->facets, mesh->texCoords);

    Log.info([fn = filename, vc = verticesCount, fc = facetsCount]
    {
      return "loaded " + fn + ": " + std::to_string(vc) + " vertices, " + std::to_string(fc) + " faces";
    });

    return mesh;
  }

  void Mesh::setTreeBalancer(std::unique_ptr<const KDTreeBalancer> newBalancer)
  {
    this->balancer = std::move(newBalancer);
    graph.reset();
    for (const auto* node : nodes)
    {
      delete node;
    }
    nodes.clear();
    Log.info([n = facets.size()] { return "Building culling tree for mesh (" + std::to_string(n) + " faces) ..."; });
    computeNodes(facets, nodes);
    buildGraph();
    Log.info([] { return "done"; });
  }

  const std::vector<Float4>& Mesh::getVertices() const noexcept
  {
    return vertices;
  }

  const std::vector<Facet>& Mesh::getFacets() const noexcept
  {
    return facets;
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
    computeFacets(vertices, facetIndices, facets);
    computeNormals(
      vertices, facetIndices, facets, vertexNormals, flatNormals, smoothNormals, planeNormals, facetEdges,
      weightedNormals
    );

    if (!graph)
    {
      return true;
    }
    // each facet in one leaf
    if (graph->leafGeometry.size() == nodes.size() && refits < MaxRefits)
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
    graph = balancer ? balancer->build(nodes) : nullptr;
    builtCost = graph ? graphCost() : Zero<Float>();
    refits = Zero<ASizeT>();

    const auto entries = graph ? graph->leafGeometry.size() : Zero<ASizeT>();
    leafFacetIndices.resize(entries);
    for (auto entry = ASizeT{0}; entry < entries; ++entry)
    {
      const auto* node = graph->leafGeometry[entry];
      assert(dynamic_cast<const MeshGeometryNode*>(node));
      leafFacetIndices[entry] = static_cast<std::uint32_t>(static_cast<const MeshGeometryNode*>(node)->index);
    }
    packLeafFacets();
  }

  Float Mesh::graphCost() const
  {
    // without an extent, a tree costs nothing
    return graph->cost(KDTreeBalancer::buildParameters(nodes.size()))
      / std::max(surfaceArea(graph->rootBounding), std::numeric_limits<Float>::min());
  }

  void Mesh::packLeafFacets()
  {
    const auto entries = leafFacetIndices.size();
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
        const auto& normals = planeNormals[leafFacetIndices[first + lane]];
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

  void Mesh::clear() noexcept
  {
    graph.reset();

    for (const auto* node : nodes)
    {
      delete node;
    }
    nodes.clear();

    vertices.clear();
    vertexNormals.clear();

    facetIndices.clear();
    facets.clear();
    texCoords.clear();
    flatNormals.clear();
    smoothNormals.clear();
    planeNormals.clear();
    facetEdges.clear();
    leafPlaneNormalBlocks.clear();
    leafFacetIndices.clear();
    weightedNormals.clear();
  }

  void Mesh::setupMesh(const bool standardize)
  {
    bounding = standardize ? computeStandardMesh(vertices) : computeBounding(vertices);
    if (const auto removed = removeDegenerateFacets(vertices, facetIndices))
    {
      Log.warn([removed] { return "Removed " + std::to_string(removed) + " facets without area"; });
    }
    computeFacets(vertices, facetIndices, facets);
    computeNormals(
      vertices, facetIndices, facets, vertexNormals, flatNormals, smoothNormals, planeNormals, facetEdges,
      weightedNormals
    );
    // most meshes don't deform
    weightedNormals = std::vector<FacetNormals>();
    computeNodes(facets, nodes);
    buildGraph();
  }
}
