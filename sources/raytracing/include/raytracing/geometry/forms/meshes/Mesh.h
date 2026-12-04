#pragma once

#include "../Form.h"

#include "../../partitioning/KDTreeBalancer.h"
#include "../../partitioning/KDTreeTraverser.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct Mesh final : Form, GeometryNodesTraverser<FacetIntersection> {
    // How far deform() lets the KD-tree's SAH cost, per the surface area of its root's box, grow over that of the last
    // build, and how often it refits a tree at most. The cost tells where a deformation breaks the tree up, but not how
    // much better a new one would be, as where the mesh returns from the form its tree was built in.
    static constexpr auto RebuildCostRatio = static_cast<Float>(1.25);
    static constexpr ASizeT MaxRefits = 32;

    Mesh() noexcept;

    Mesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    ) noexcept;

    ~Mesh() override;

    // Form interface

    AxisAlignedBoundingBox getBounding() const noexcept override;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *const originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *const originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] ASizeT getFaceCount() const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return static_cast<Float>(9.377283);
    }

    // GeometryNodesTraverser interface

    [[nodiscard]] Float findNearestIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const FacetIntersection *originIntersection,
        FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const FacetIntersection *originIntersection,
        FacetIntersection &intersectionOut
    ) const noexcept override;

    void setTreeBalancer(std::unique_ptr<const KDTreeBalancer> balancer);

    // the vertices in the mesh's space, as the facets index them
    [[nodiscard]] const std::vector<Float4> &getVertices() const noexcept;

    // the facets' corners in the mesh's space, counterclockwise seen from outside
    [[nodiscard]] const std::vector<Facet> &getFacets() const noexcept;

    // Moves the vertices to the positions in the mesh's space (one per vertex, in their order) and brings the normals
    // and the KD-tree along; the facets and their texture coordinates stay. A tree that holds each facet in one leaf
    // (ObjectSAHKDTreeBalancer) is refitted, and built anew where it got too expensive or old (RebuildCostRatio,
    // MaxRefits); one that splits facets by planes is always built anew. Returns false where it was. A facet without
    // area can't be hit until it has one again, but those that a loaded mesh had are gone.
    // Not while rays are traced (Raytracer::enqueueWork); then Scene::updateSceneGraph with the objects of this form.
    bool deform(std::span<const Float4> positions);

    // KD-tree over the facets; nullptr if the mesh was built without a balancer
    [[nodiscard]] const KDTreeRoot *getGraph() const noexcept;

    // Builders and test methods. With a traverser and a balancer, the mesh intersects through a KD-tree over its facets
    // as a loaded one does; without them, it tests every facet.

    [[nodiscard]] static std::unique_ptr<Mesh> buildCubeMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr
    );

    [[nodiscard]] static std::unique_ptr<Mesh> buildPlaneMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr
    );

    [[nodiscard]] static std::unique_ptr<Mesh> buildTriangleMesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr
    );

    // The convex loft between two convex outlines in the planes y = -1 (bottom) and y = 1 (top), their points as
    // (x, z) in either order around the y axis: their convex hull, the side's facets from each edge of one outline to
    // the other outline's point that lies farthest out along the edge's outward normal (so that a rectangle and a disc
    // join by flat triangles and curved patches), and the caps as flat fans. Each outline needs 3 points or more. The
    // mesh keeps its coordinates (unlike a loaded one, which is centered and scaled); the side's facets share their
    // points (smooth normals), the caps have points of their own (flat normals, +y and -y). topPlacement, where given,
    // places the top's points (x, z) elsewhere (a tilted top: a plane through them); the facets stay those of the
    // loft. The slabs, where given, are closed convex blocks added to the mesh with flat faces: each its 8 corners, a
    // quadrilateral face's 4 and the 4 across from them in the same order.
    [[nodiscard]] static std::unique_ptr<Mesh> buildLoftMesh(
        std::vector<Float2> bottom, std::vector<Float2> top,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr,
        const std::function<Float4(const Float2&)>& topPlacement = nullptr,
        const std::vector<std::array<Float4, 8>>& slabs = {}
    );

    [[nodiscard]] static std::unique_ptr<Mesh> loadFromOffFile(
        const std::string &filename, bool flipNormals, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    );

  protected:
    AxisAlignedBoundingBox bounding;

    // each has a size equal to the count of vertices
    std::vector<Float4> vertices; // raw
    std::vector<Float4> vertexNormals;

    // each has size equal to the count of facetsIndices
    std::vector<UInt3> facetIndices; // per facet indices to vertices
    std::vector<Facet> facets;
    std::vector<Facet> texCoords;
    std::vector<Float4> flatNormals; // per facet
    std::vector<FacetNormals> smoothNormals;
    // intermediate for Havel intersection test
    std::vector<FacetNormals> planeNormals;
    // intermediate for Möller intersection test
    std::vector<FacetEdges> facetEdges;

    // The elements of graph->leafGeometry in the same order, so a leaf is a range of entries: plane normals in blocks of
    // FacetLanes::SIZE for the batch Havel test (lane i of block b is entry FacetLanes::SIZE * b + i), and the facet
    // index of every entry
    std::vector<FacetNormalsBlock> leafPlaneNormalBlocks;
    std::vector<std::uint32_t> leafFacetIndices;

    PGeometryNodeList nodes;
    std::unique_ptr<KDTreeRoot> graph;

    // what a ray through the graph's box cost by the SAH when the graph was built, and how often it was refitted since
    Float builtCost{};
    ASizeT refits{};

    // each facet's part in its vertices' normals, kept from deform() to deform(): the memory costs more than the sums
    std::vector<FacetNormals> weightedNormals;

    std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser;
    std::unique_ptr<const KDTreeBalancer> balancer;

    void clear() noexcept;

    // The facets, normals and KD-tree of the vertices and facet indices; standardize centers and scales the vertices
    // first (a loaded mesh's bounds), else they stay as they are
    void setupMesh(bool standardize = true);

    // The KD-tree of the nodes, if there is a balancer
    void buildGraph();

    // what a ray through the graph's box costs by the SAH
    [[nodiscard]] Float graphCost() const;

    // Fills leafPlaneNormalBlocks from the plane normals, by leafFacetIndices
    void packLeafFacets();
  };
}
