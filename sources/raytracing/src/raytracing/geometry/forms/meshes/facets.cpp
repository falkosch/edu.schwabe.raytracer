#include "raytracing/geometry/forms/meshes/facets.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"

#include <algorithm>


namespace raytracer
{
    namespace
    {
        // planeNormal = edge1 x edge2, whose length is |edge1| |edge2| sin(angle): collinear vertices leave a sine near
        // the rounding error
        [[nodiscard]] bool hasNoArea(const Float4& edge1, const Float4& edge2, const Float4& planeNormal) noexcept
        {
            constexpr auto MaxSineSquared = static_cast<Float>(1e-12);
            return dot3(planeNormal, planeNormal) <= MaxSineSquared * dot3(edge1, edge1) * dot3(edge2, edge2);
        }
    }

    ASizeT removeDegenerateFacets(const std::vector<Float4>& vertices, std::vector<UInt3>& facetIndices) noexcept
    {
        const auto count = facetIndices.size();
        std::erase_if(facetIndices, [&vertices](const UInt3& indices)
        {
            const auto& v0 = vertices[x(indices)];
            const auto edge1 = vertices[y(indices)] - v0;
            const auto edge2 = vertices[z(indices)] - v0;
            return hasNoArea(edge1, edge2, cross3(edge1, edge2));
        });
        return count - facetIndices.size();
    }

    void computeFacets(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices, std::vector<Facet>& facets
    ) noexcept
    {
        facets.resize(facetIndices.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetIndices.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            auto& indices = facetIndices[index];
            facets[index] = Facet{vertices[x(indices)], vertices[y(indices)], vertices[z(indices)]};
        }
    }

    void computeNormals(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices, const std::vector<Facet>& facets,
        std::vector<Float4>& vertexNormals, std::vector<Float4>& flatNormals, std::vector<FacetNormals>& smoothNormals,
        std::vector<FacetNormals>& planeNormals, std::vector<FacetEdges>& facetEdges,
        std::vector<FacetNormals>& weightedNormals
    ) noexcept
    {
        auto vertexCount = vertices.size();
        vertexNormals.resize(vertexCount);

        auto facetsCount = facets.size();
        flatNormals.resize(facetsCount);
        smoothNormals.resize(facetsCount);
        planeNormals.resize(facetsCount);
        facetEdges.resize(facetsCount);
        weightedNormals.resize(facetsCount);

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facets.size()); i++)
        {
            auto index = static_cast<ASizeT>(i);

            // edges in counter-clockwise order
            auto& facet = facets[index];
            auto edge1 = facet.v1 - facet.v0;
            auto edge2 = facet.v2 - facet.v0;
            facetEdges[index] = FacetEdges{edge1, edge2};

            auto planeNormal0 = cross3(edge1, edge2);
            if (hasNoArea(edge1, edge2, planeNormal0))
            {
                planeNormals[index] = FacetNormals{Zero<Float4>()};
                flatNormals[index] = Zero<Float4>();
                weightedNormals[index] = FacetNormals{Zero<Float4>()};
                continue;
            }
            auto planeNormal1 = cross3(edge2, planeNormal0);
            auto planeNormal2 = cross3(planeNormal0, edge1);
            planeNormals[index] = FacetNormals{
                replaceW(planeNormal0, -dot3(facet.v0, planeNormal0)),
                replaceW(planeNormal1, -dot3(facet.v0, planeNormal1)),
                replaceW(planeNormal2, -dot3(facet.v0, planeNormal2))
            };
            planeNormals[index].v1 /= dotv(planeNormals[index].v1, facet.v1);
            planeNormals[index].v2 /= dotv(planeNormals[index].v2, facet.v2);

            auto flatNormal = normalize3(planeNormal0);
            flatNormals[index] = flatNormal;

            // calculate weighted face normal part for the vertex normals
            auto l0 = length3v(edge1);
            auto l1 = length3v(facet.v1 - facet.v2);
            auto l2 = length3v(edge2);
            weightedNormals[index] =
                FacetNormals{flatNormal / (l0 * l2), flatNormal / (l1 * l0), flatNormal / (l2 * l1)};
        }

        // The vertices' sums in the facets' order, on one thread: sums per thread would add in an order that changes
        // with the number of threads, and the normals (and with them the image) in their last bits
        std::ranges::fill(vertexNormals, Zero<Float4>());
        for (auto index = Zero<ASizeT>(); index < facetsCount; ++index)
        {
            auto& indices = facetIndices[index];
            vertexNormals[x(indices)] += weightedNormals[index].v0;
            vertexNormals[y(indices)] += weightedNormals[index].v1;
            vertexNormals[z(indices)] += weightedNormals[index].v2;
        }

        // normalize vertex-normals; a vertex of no facet keeps a zero normal, and so does one whose facet normals cancel
        // out, the smooth normals below then fall back to the flat normal
#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(vertices.size()); i++)
        {
            auto index = static_cast<ASizeT>(i);
            if (const auto& accumulated = vertexNormals[index]; !allTrue3(accumulated == Zero<Float4>()))
            {
                vertexNormals[index] = normalize3(accumulated);
            }
        }

        // build smooth normals
#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facets.size()); i++)
        {
            auto index = static_cast<ASizeT>(i);
            auto& indices = facetIndices[index];
            auto& normalV0 = vertexNormals[x(indices)];
            auto& normalV1 = vertexNormals[y(indices)];
            auto& normalV2 = vertexNormals[z(indices)];
            auto& flatNormal = flatNormals[index];

            smoothNormals[index] = FacetNormals{
                select(dot3(flatNormal, normalV0) < Sin45<Float>(), flatNormal, normalV0),
                select(dot3(flatNormal, normalV1) < Sin45<Float>(), flatNormal, normalV1),
                select(dot3(flatNormal, normalV2) < Sin45<Float>(), flatNormal, normalV2)
            };
        }
    }

    void computeNodes(const std::vector<Facet>& facets, PGeometryNodeList& nodes) noexcept
    {
        nodes.resize(facets.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facets.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            nodes[index] = new MeshGeometryNode{index, facets[index]};
        }
    }

    Float computeFacetIntersection(
        const ASizeT intersected, const Float4& uvAndDistance, const RayCast& rayCast,
        const std::vector<FacetTexCoords4>& texCoords, const std::vector<Float4>& flatNormals,
        const std::vector<FacetNormals>& smoothNormals, const PGeometryNodeList& nodes,
        FacetIntersection& intersectionOut
    ) noexcept
    {
        const auto distance = zzzz(uvAndDistance);

        // missed intersections do not require any computations
        if (anyTrue(outOfReach(rayCast, distance)))
        {
            return rayCast.maxDistance;
        }

        const auto vertex = rayCast.ray.origin + distance * rayCast.ray.direction;
        intersectionOut.msVertex = vertex;
        intersectionOut.vertex = vertex;

        auto& surfaceNormal = flatNormals[intersected];
        intersectionOut.msSurfaceNormal = surfaceNormal;
        intersectionOut.surfaceNormal = surfaceNormal;

        intersectionOut.smoothedNormal = normalize3(baryCenter(uvAndDistance, smoothNormals[intersected]));
        intersectionOut.texCoords = xy_zw(baryCenter(uvAndDistance, texCoords[intersected]), OneW<Float4>());
        intersectionOut.node = nodes[intersected];

        return z(uvAndDistance);
    }
}