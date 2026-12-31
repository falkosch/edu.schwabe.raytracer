#pragma once

#include "../Form.h"

#include "../../partitioning/KDTreeBalancer.h"
#include "../../partitioning/KDTreeTraverser.h"
#include "../landscape/DugGround.h"
#include "../landscape/HeightGrid.h"
#include "../tree/TreeFacets.h"
#include "CutoutMask.h"
#include "FacetSurface.h"
#include "FacetTangents.h"
#include "MeshGeometryNode.h"
#include "MeshMaterial.h"
#include "MeshMemory.h"
#include "NormalMap.h"
#include "ObjModel.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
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

    // How many crossings of a ray's line with its facets findSpans sorts at once, the nearest ones: beyond them, the
    // spans are known from where the ray looks again (SpanList::knownUntil)
    static constexpr ASizeT MaxCrossings = 64;

    Mesh() noexcept;

    Mesh(
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    ) noexcept;

    ~Mesh() override;

    // Form interface

    AxisAlignedBoundingBox getBounding() const noexcept override;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] ASizeT getFaceCount() const noexcept override;

    // Where it is closed (isClosed): then it bounds a solid, an operand of CSG forms
    [[nodiscard]] bool isSolid() const noexcept override;

    // The spans between its facets' crossings with the ray's line, all of them up to where it leaves the mesh's box
    // through the KD-tree, sorted: an entry where a facet faces the ray, an exit where it faces away. A crossing near a
    // facet's edges, where the rounding of the facet block test's coordinates could let it pass between two facets,
    // decides by the watertight test (Woop et al. 2013). Crossings at one distance (an edge or vertex that several
    // facets share) count as one, by the way most of them go. The ray starts
    // inside by how often it leaves the mesh ahead more than it enters it (the winding number), so that nested and
    // overlapping parts count as one solid. Only a closed mesh has spans; none where it isn't.
    void findSpans(const RayCast &rayCast, SpanList &spansOut) const noexcept override;

    // The intersection at a bound of its spans: the facet (the bound's surface) where the ray's line crosses it
    void spanIntersection(
        const RayCast &rayCast, const SpanBound &bound, FacetIntersection &intersectionOut
    ) const noexcept override;

    // Those of the hit's facet: the texture coordinates grow evenly over it, and the smooth normals from corner to
    // corner give the curvature (a mesh of flat facets is flat). Without a normal map's bumps
    [[nodiscard]] SurfaceDifferentials
    differentialsAt(const RayCast &rayCast, const FacetIntersection &hit) const noexcept override;

    // Over the hit's facet, by its corners' normals: half the way to the mean of its point's feet on the planes across
    // them, weighed by its barycentric coordinates (after Hanika 2021, "Hacking the Shadow Terminator")
    [[nodiscard]] bool smoothPointAt(const FacetIntersection &hit, SmoothPoint &pointOut) const noexcept override;

    // Whether any of its file's materials has a cutout or a normal map
    [[nodiscard]] bool hasImageMaps() const noexcept override;

    [[nodiscard]] Float4
    filteredNormal(const FacetIntersection &hit, const Float4 &footprint) const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return static_cast<Float>(9.377283);
    }

    // Its spans go on through the whole mesh where its nearest test ends at the first hit: 2.2 to 2.4 times its
    // cycles for coherent rays, 1.3 to 1.6 times for incoherent ones (mesh_benchmarks.cpp)
    static constexpr auto SpanCostsRatio = static_cast<Float>(1.8);

    [[nodiscard]] Float getSpanCosts() const noexcept override {
      return SpanCostsRatio * getIndividualIntersectionCosts();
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

    // The facets' corners in the mesh's space, counterclockwise seen from outside: built from the vertices when
    // asked (the mesh keeps the facets as indices)
    [[nodiscard]] std::vector<Facet> getFacets() const;

    // The facets without what the cutouts take away of them, for what takes the mesh by its facets (a form light): a
    // facet that a mask cuts as the parts of it that are there (addCoveredParts); getFacets without cutouts
    [[nodiscard]] std::vector<Facet> getCoveredFacets() const;

    // The same of the facets that name one of its materials alone (as the hits do)
    [[nodiscard]] std::vector<Facet> getCoveredFacets(UInt_32 material) const;

    // The materials of its file (an OBJ file's material library), which its facets name from 1 in the hits
    // (FacetIntersection::material; 0 for a facet without one: the object's own). None for the other meshes. A hit at
    // a bound of its spans names none: CSG forms number their operands' materials.
    [[nodiscard]] const std::vector<MeshMaterial> &getMaterials() const noexcept;

    // The least share of a ray's width that a cutout must cover to be hit, and must leave free to let a part of the ray
    // through: a byte's steps leave less uncertain
    static constexpr auto MinCoverage = static_cast<Float>(0.02);

    // The cutouts of one of its file's materials (from 1, as the hits name them): where the mask doesn't cover a
    // facet of that material, no ray hits it, neither a nearest nor an any hit (shadows, reflections, the rays of a
    // light: the surface isn't there). By the facets' own texture coordinates, whatever an object's texture transform
    // is and whatever material replaces the file's: cutouts are the mesh's shape. A ray with a width
    // (hasWidth(RayCast)) hits a facet where the mask covers at least MinCoverage of it, and the hit tells how much
    // (FacetIntersection::coverage). nullptr: none. A closed mesh stays the solid it is for its spans, whose bounds
    // tell where they are cut out (SpanBound::cutOut: a CSG form shows no surface there); a form light takes the
    // facets' parts that are there (getCoveredFacets). Not while rays are traced.
    void setCutout(ASizeT material, std::shared_ptr<const CutoutMask> mask);
    [[nodiscard]] const CutoutMask *getCutout(ASizeT material) const noexcept;

    // The normal map of one of its file's materials (from 1): the hits on that material's facets have their smooth
    // normal bent by it (NormalMap::bend, with the corners' tangents: computeTangents, or the file's own), by the
    // facets' own texture coordinates, as the cutouts; a nearest hit's only: an any hit (a shadow ray's occluder)
    // keeps the facet's smooth normal. By the map at the hit's point; filteredNormal has its mean over a ray's
    // footprint. nullptr: none. Not while rays are traced.
    void setNormalMap(ASizeT material, std::shared_ptr<const NormalMap> map);
    [[nodiscard]] const NormalMap *getNormalMap(ASizeT material) const noexcept;

    // Moves the vertices to the positions in the mesh's space (one per vertex, in their order) and brings the normals
    // and the KD-tree along (computed normals, also where a file gave its own); the facets and their texture
    // coordinates stay (with a normal map, the tangents are computed anew). A tree that holds each facet in one leaf
    // (ObjectSAHKDTreeBalancer) is refitted, and built anew where it got too expensive or old (RebuildCostRatio,
    // MaxRefits); one that splits facets by planes is always built anew. Returns false where it was. A facet without
    // area can't be hit until it has one again, but those that a loaded mesh had are gone.
    // Not while rays are traced (Raytracer::enqueueWork); then Scene::updateSceneGraph with the objects of this form.
    bool deform(std::span<const Float4> positions);

    // KD-tree over the facets; nullptr if the mesh was built without a balancer
    [[nodiscard]] const KDTreeRoot *getGraph() const noexcept;

    // Whether its facets close up into the surface of a solid: each edge (between two of the vertices' positions, so
    // that facets with points of their own join too) run along by as many facets one way as the other, as where each
    // edge lies between two facets counterclockwise seen from outside. Facets without area left out by the loading
    // don't count; a deformation keeps it as it was.
    [[nodiscard]] bool isClosed() const noexcept;

    // Whether it glows from both sides of its facets where it is a light: a sheet or a bowl does, a closed mesh and a
    // part of a solid's surface (buildPartMesh) don't
    [[nodiscard]] bool isTwoSided() const noexcept;

    // The bytes it holds, by what they are for
    MeshMemory getMemory() const noexcept;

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

    // The block of ground under a landscape's heights (generateLandscape), from as far below its lowest point as depth
    // (above 0) up to it: 2 facets per cell with smooth normals, split along the diagonal between whose ends the
    // heights differ less (a ridge or a valley runs along it, not across), its sides and its bottom with points of
    // their own. A closed mesh in the grid's own coordinates, its texture coordinates once over the whole ground, v
    // growing towards -z. dug: the facets of the cells that pits reach (digPits), whose bare earth is a material of
    // the mesh (TreeEarthMaterial: what the roots tore out of it)
    [[nodiscard]] static std::unique_ptr<Mesh> buildLandscapeMesh(
        const HeightGrid& ground, Float depth,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr, const DugGround& dug = {}
    );

    // A tree's surface (treeFacets) in its own coordinates, open where its branches begin in one another and with
    // leaves of a single sheet. Its bark is the object's own material, the rest materials of the mesh: the leaves
    // (TreeLeavesMaterial, withered ones TreeDeadLeavesMaterial), the wood where it broke (TreeWoodMaterial), the
    // earth on the roots of one that a storm tore out (TreeEarthMaterial) and the fungi on a dead one's trunk
    // (TreeFungiMaterial), each where the tree has it
    [[nodiscard]] static std::unique_ptr<Mesh> buildTreeMesh(
        TreeFacets facets, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr
    );

    // Their names
    static constexpr auto TreeLeavesMaterial = "leaves";
    static constexpr auto TreeDeadLeavesMaterial = "dead leaves";
    static constexpr auto TreeWoodMaterial = "wood";
    static constexpr auto TreeEarthMaterial = "earth";
    static constexpr auto TreeFungiMaterial = "fungi";

    // Facets of another form as they are, with flat normals (formPart). ofSolid: whether they are a part of a solid's
    // surface, which has no other side
    [[nodiscard]] static std::unique_ptr<Mesh> buildPartMesh(
        std::span<const Facet> facets, bool ofSolid,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser = nullptr,
        std::unique_ptr<const KDTreeBalancer> balancer = nullptr
    );

    [[nodiscard]] static std::unique_ptr<Mesh> loadFromOffFile(
        const std::string &filename, bool flipNormals, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    );

    // The mesh of a Wavefront OBJ file (parseOBJ), centered and scaled as an OFF file's: the file's texture
    // coordinates (the mesh's own, around its center, for the facets without), its normals (computed ones for the
    // facets without: flat, or smoothed among the facets of their smoothing group) and its materials, by its
    // libraries beside it (parseMTL; a material none of them describes has the defaults, with a warning). A facet
    // whose normals point to the other side than its corners' order tells is turned around: the normals tell the
    // outside. A file that doesn't read gives a mesh without faces.
    [[nodiscard]] static std::unique_ptr<Mesh> loadFromObjFile(
        const std::string &filename, std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    );

    // The mesh of a glTF 2.0 file (loadGltf: .gltf or .glb), centered and scaled as the others: the triangles of its
    // scene with its nodes' transforms, its texture coordinates, normals (flat without) and materials, and its tangents
    // where a material has a normal map (computed ones for the facets without). name: what the materials' images are
    // named after (GltfImageName, "chair.glb#2"). What the file asks for and isn't supported gives a warning; a file
    // that doesn't read gives a mesh without faces.
    [[nodiscard]] static std::unique_ptr<Mesh> loadFromGltfFile(
        const std::string& filename, const std::string& name,
        std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser,
        std::unique_ptr<const KDTreeBalancer> balancer
    );

protected:
    AxisAlignedBoundingBox bounding;

    // has a size equal to the count of vertices
    std::vector<Float4> vertices; // raw

    // each has size equal to the count of facetsIndices
    std::vector<UInt3> facetIndices; // per facet indices to vertices
    // what a hit reads of its facet: the corners' normals and texture coordinates
    std::vector<FacetSurface> surfaces;
    // the material each facet names (0: none), empty where none of them names one
    std::vector<UInt_32> facetMaterials;
    std::vector<MeshMaterial> materials;
    // The cutouts and the normal maps by the material's number (0: none), each empty where no material has one
    std::vector<std::shared_ptr<const CutoutMask>> cutouts;
    std::vector<std::shared_ptr<const NormalMap>> normalMaps;
    // the tangents of the facets' corners, only where the mesh has a normal map or its file gave some
    std::vector<FacetTangents> tangents;
    // The planes of the Havel intersection test per facet: the leaves' blocks are made of them. Kept only by a mesh
    // that tests its facets one by one (without a KD-tree or a traverser) and by one that was deformed; the others
    // have the planes in the blocks alone (and compute a facet's anew where they need it: facetPlanes).
    std::vector<FacetNormals> planeNormals;

    // The elements of graph->leafGeometry in the same order, so a leaf is a range of entries: plane normals in blocks of
    // FacetLanes::SIZE for the batch Havel test (lane i of block b is entry FacetLanes::SIZE * b + i). An entry's
    // facet is its node's (facetOfEntry).
    std::vector<FacetNormalsBlock> leafPlaneNormalBlocks;

    // A geometry node per facet, which find their corners by facetSource, and the list of them (pointers into
    // facetNodes) that the balancers take: kept only by a mesh that tests its facets one by one, the others list
    // their nodes for a tree's build
    MeshFacetSource facetSource;
    std::vector<MeshGeometryNode> facetNodes;
    PGeometryNodeList nodes;
    std::unique_ptr<KDTreeRoot> graph;

    // what a ray through the graph's box cost by the SAH when the graph was built, and how often it was refitted since
    Float builtCost{};
    ASizeT refits{};

    bool closed{};
    bool partOfSolid{};

    // What the set-up computes the surfaces from, released after it: the vertices' normals, the facets' flat and
    // smooth normals and each facet's part in its vertices' normals. deform() computes them anew, the smooth normals
    // into the surfaces, and keeps the others from call to call (the memory costs more than the sums).
    std::vector<Float4> vertexNormals;
    std::vector<Float4> flatNormals;
    std::vector<FacetNormals> smoothNormals;
    std::vector<FacetNormals> weightedNormals;

    std::unique_ptr<const KDTreeTraverser<FacetIntersection>> traverser;
    std::unique_ptr<const KDTreeBalancer> balancer;

    void clear() noexcept;

    // The covered facets among those that taken(index) says, of a mesh with cutouts
    template <typename Taken>
    [[nodiscard]] std::vector<Facet> coveredFacets(const Taken& taken) const;

    // The facets, normals and KD-tree of the vertices and facet indices; standardize centers and scales the vertices
    // first (a loaded mesh's bounds), else they stay as they are. keptFacets, where given, gets the places the facets
    // had before those without area were removed. closedByDesign: whether the facets close up, where the caller knows
    // it and none without area is removed (the test takes a third of a large mesh's set-up). Then comes setSurfaces.
    void setupMesh(
        bool standardize = true, std::vector<std::uint32_t> *keptFacets = nullptr,
        std::optional<bool> closedByDesign = std::nullopt
    );

    // The set-up of what a file with texture coordinates, normals and materials told (an OBJ or a glTF file): its
    // facets, the materials they name and, where the file gives them, the tangents of their corners (the side in the
    // first one's w, 0 for a facet without)
    void setUpModel(
        const std::string& filename, const ObjModel& model, std::vector<MeshMaterial> described,
        std::vector<Facet> fileTangents = {}
    );

    // Ends the set-up: the surfaces from the facets' texture coordinates and the smooth normals (setupMesh's, or
    // a file's written over them), and releases what only the set-up took
    void setSurfaces(const std::vector<FacetTexCoords4> &texCoords);

    // Releases the planes where the mesh has them in its leaves' blocks and wasn't deformed
    void releasePlanes() noexcept;

    // the corners of a facet
    Facet corners(ASizeT facet) const noexcept;

    // the facet of an entry of the tree's leafGeometry
    [[nodiscard]] ASizeT facetOfEntry(ASizeT entry) const noexcept;

    // The hit at { u, v, distance, distance } on the facet of an entry of the leaves' blocks, if within the ray's
    // reach: fills the intersection and returns the distance, else the ray's reach. bent: with the normal map's
    // bend (a nearest hit's; an any hit's smooth normal stays the facet's)
    [[nodiscard]] Float hitInLeaf(
        ASizeT entry, const Float4 &uvAndDistance, const RayCast &rayCast, FacetIntersection &intersectionOut,
        bool bent = true
    ) const noexcept;

    // The same on a facet by its index, with its own planes
    [[nodiscard]] Float hitOnFacet(
        ASizeT facet, const Float4 &uvAndDistance, const RayCast &rayCast, FacetIntersection &intersectionOut,
        bool bent = true
    ) const noexcept;

    // The intersection on a facet, wherever on it; planeNormal is its unnormalized flat normal
    void intersectionAt(
        ASizeT facet, const Float4 &planeNormal, const Float4 &uvAndDistance, const RayCast &rayCast,
        FacetIntersection &intersectionOut, bool bent = true
    ) const noexcept;

    // How much of the ray the facet covers at { u, v, distance } (a hit's barycentric coordinates and distance), by
    // its material's mask: 1 or 0 of a ray without a width, by whether it is cut out at the point
    [[nodiscard]] Float coverageAt(ASizeT facet, const Float4 &uvAndDistance, const RayCast &rayCast) const noexcept;

    // The planes of the facet's intersection test, as kept or computed anew
    FacetNormals planesOf(ASizeT facet) const noexcept;

    // { u, v, distance, distance } of the ray's point at the distance on the facet of the planes
    [[nodiscard]] static Float4
    uvAndDistanceAt(const FacetNormals& planes, const RayCast& rayCast, Float distance) noexcept;

    // A bound of the mesh's spans on the facet, cut out where its material's mask leaves the point out (whatever the
    // ray's width: a span's bound is there or not)
    [[nodiscard]] SpanBound boundAt(const RayCast& rayCast, Float distance, UInt_32 facet) const noexcept;

    // The smooth normal at the barycentric coordinates of the facet (each the same in every lane) bent by a normal
    // map's normal there (NormalMap::bend), w 0
    [[nodiscard]] Float4 bentNormal(
        ASizeT facet, const Float4& u, const Float4& v, const Float4& mapped, const Float4& flatNormal
    ) const noexcept;

    // Bends the hit's smooth normal by its material's normal map, where that has one
    void bendNormal(ASizeT facet, const Float4& uvAndDistance, FacetIntersection& intersectionOut) const noexcept;

    // The KD-tree of the nodes, if there is a balancer
    void buildGraph();

    // what a ray through the graph's box costs by the SAH
    [[nodiscard]] Float graphCost() const;

    // Fills leafPlaneNormalBlocks from the plane normals, by leafFacetIndices
    void packLeafFacets();
  };
}
