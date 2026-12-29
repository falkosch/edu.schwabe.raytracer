#include "raytracing/geometry/forms/meshes/facets.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"

#include <algorithm>
#include <cstdint>
#include <numeric>

namespace raytracer
{
    namespace
    {
        // planeNormal = edge1 x edge2, whose length is |edge1| |edge2| sin(angle): collinear vertices leave a sine near
        // the rounding error. Nor has a facet an area whose corners are no numbers
        [[nodiscard]] bool hasNoArea(const Float4& edge1, const Float4& edge2, const Float4& planeNormal) noexcept
        {
            constexpr auto MaxSineSquared = static_cast<Float>(1e-12);
            return !(dot3(planeNormal, planeNormal) > MaxSineSquared * dot3(edge1, edge1) * dot3(edge2, edge2));
        }

        // Havel's planes of a facet with area, from its edges at v0 and their cross product
        [[nodiscard]] FacetNormals planesOf(
            const Facet& facet, const Float4& edge1, const Float4& edge2, const Float4& planeNormal0
        ) noexcept
        {
            const auto planeNormal1 = cross3(edge2, planeNormal0);
            const auto planeNormal2 = cross3(planeNormal0, edge1);
            auto planes = FacetNormals{
                replaceW(planeNormal0, -dot3(facet.v0, planeNormal0)),
                replaceW(planeNormal1, -dot3(facet.v0, planeNormal1)),
                replaceW(planeNormal2, -dot3(facet.v0, planeNormal2))
            };
            planes.v1 /= dotv(planes.v1, facet.v1);
            planes.v2 /= dotv(planes.v2, facet.v2);
            return planes;
        }
    }

    ASizeT removeDegenerateFacets(
        const std::vector<Float4>& vertices, std::vector<UInt3>& facetIndices, std::vector<std::uint32_t>* const kept
    )
    {
        const auto count = facetIndices.size();
        if (kept)
        {
            kept->clear();
            kept->reserve(count);
        }
        auto remaining = Zero<ASizeT>();
        for (auto place = Zero<ASizeT>(); place < count; ++place)
        {
            const auto indices = facetIndices[place];
            const auto& v0 = vertices[x(indices)];
            const auto edge1 = vertices[y(indices)] - v0;
            const auto edge2 = vertices[z(indices)] - v0;
            if (hasNoArea(edge1, edge2, cross3(edge1, edge2)))
            {
                continue;
            }
            if (kept)
            {
                kept->push_back(static_cast<std::uint32_t>(place));
            }
            facetIndices[remaining++] = indices;
        }
        facetIndices.resize(remaining);
        return count - facetIndices.size();
    }

    std::vector<std::uint32_t> positionNumbers(const std::vector<Float4>& vertices)
    {
        std::vector<std::uint32_t> order(vertices.size());
        std::iota(order.begin(), order.end(), std::uint32_t{0});
        const auto less = [&vertices](const std::uint32_t a, const std::uint32_t b)
        {
            const auto& p = vertices[a];
            const auto& q = vertices[b];
            return x(p) != x(q) ? x(p) < x(q) : y(p) != y(q) ? y(p) < y(q) : z(p) < z(q);
        };
        std::ranges::sort(order, less);
        std::vector<std::uint32_t> position(vertices.size());
        for (auto i = Zero<ASizeT>(); i < order.size(); ++i)
        {
            position[order[i]] = i > Zero<ASizeT>() && !less(order[i - 1], order[i]) ? position[order[i - 1]]
                                                                                       : order[i];
        }
        return position;
    }

    bool isClosedSurface(const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices)
    {
        const auto position = positionNumbers(vertices);

        // the edges one way and the other: closed where they are the same
        std::vector<std::uint64_t> edges;
        std::vector<std::uint64_t> reversed;
        edges.reserve(3 * facetIndices.size());
        reversed.reserve(3 * facetIndices.size());
        for (const auto& indices : facetIndices)
        {
            const std::uint32_t corners[] = {position[x(indices)], position[y(indices)], position[z(indices)]};
            for (auto corner = Zero<ASizeT>(); corner < 3; ++corner)
            {
                const std::uint64_t from = corners[corner];
                const std::uint64_t to = corners[(corner + 1) % 3];
                edges.push_back(from << 32 | to);
                reversed.push_back(to << 32 | from);
            }
        }
        std::ranges::sort(edges);
        std::ranges::sort(reversed);
        return !edges.empty() && edges == reversed;
    }

    Facet facetCorners(const std::vector<Float4>& vertices, const UInt3& indices) noexcept
    {
        return Facet{vertices[x(indices)], vertices[y(indices)], vertices[z(indices)]};
    }

    void computeFacets(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices, std::vector<Facet>& facets
    )
    {
        facets.resize(facetIndices.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetIndices.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            facets[index] = facetCorners(vertices, facetIndices[index]);
        }
    }

    void computeNormals(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices,
        std::vector<Float4>& vertexNormals, std::vector<Float4>& flatNormals, std::vector<FacetNormals>& smoothNormals,
        std::vector<FacetNormals>& planeNormals, std::vector<FacetNormals>& weightedNormals,
        std::vector<FacetSurface>* const surfaces
    )
    {
        auto vertexCount = vertices.size();
        vertexNormals.resize(vertexCount);

        auto facetsCount = facetIndices.size();
        flatNormals.resize(facetsCount);
        if (!surfaces)
        {
            smoothNormals.resize(facetsCount);
        }
        planeNormals.resize(facetsCount);
        weightedNormals.resize(facetsCount);

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetsCount); i++)
        {
            auto index = static_cast<ASizeT>(i);

            // edges in counter-clockwise order
            const auto facet = facetCorners(vertices, facetIndices[index]);
            auto edge1 = facet.v1 - facet.v0;
            auto edge2 = facet.v2 - facet.v0;

            auto planeNormal0 = cross3(edge1, edge2);
            if (hasNoArea(edge1, edge2, planeNormal0))
            {
                planeNormals[index] = FacetNormals{Zero<Float4>()};
                flatNormals[index] = Zero<Float4>();
                weightedNormals[index] = FacetNormals{Zero<Float4>()};
                continue;
            }
            planeNormals[index] = planesOf(facet, edge1, edge2, planeNormal0);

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
        for (auto i = int{0}; i < static_cast<int>(facetsCount); i++)
        {
            auto index = static_cast<ASizeT>(i);
            auto& indices = facetIndices[index];
            auto& normalV0 = vertexNormals[x(indices)];
            auto& normalV1 = vertexNormals[y(indices)];
            auto& normalV2 = vertexNormals[z(indices)];
            auto& flatNormal = flatNormals[index];

            const FacetNormals smooth{
                select(dot3(flatNormal, normalV0) < Sin45<Float>(), flatNormal, normalV0),
                select(dot3(flatNormal, normalV1) < Sin45<Float>(), flatNormal, normalV1),
                select(dot3(flatNormal, normalV2) < Sin45<Float>(), flatNormal, normalV2)
            };
            if (surfaces)
            {
                (*surfaces)[index].setNormals(smooth, planeNormals[index].v0);
            }
            else
            {
                smoothNormals[index] = smooth;
            }
        }
    }

    void computeNodes(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices, MeshFacetSource& source,
        std::vector<MeshGeometryNode>& facetNodes
    )
    {
        // one allocation for all of them: a node per facet from the heap took 48 bytes each instead of 24, and the
        // threads' allocations waited for each other
        facetNodes.resize(facetIndices.size());
        source = MeshFacetSource{vertices.data(), facetIndices.data(), facetNodes.data()};

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetNodes.size()); i++)
        {
            facetNodes[static_cast<ASizeT>(i)] = MeshGeometryNode{source};
        }
    }

    void listNodes(std::vector<MeshGeometryNode>& facetNodes, PGeometryNodeList& nodes)
    {
        nodes.resize(facetNodes.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetNodes.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            nodes[index] = &facetNodes[index];
        }
    }

    FacetNormals facetPlanes(const Facet& facet) noexcept
    {
        const auto edge1 = facet.v1 - facet.v0;
        const auto edge2 = facet.v2 - facet.v0;
        const auto planeNormal0 = cross3(edge1, edge2);
        return hasNoArea(edge1, edge2, planeNormal0)
                   ? FacetNormals{Zero<Float4>()}
                   : planesOf(facet, edge1, edge2, planeNormal0);
    }

    void computePlanes(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices,
        std::vector<FacetNormals>& planeNormals
    )
    {
        planeNormals.resize(facetIndices.size());

#pragma omp parallel for
        for (auto i = int{0}; i < static_cast<int>(facetIndices.size()); i++)
        {
            const auto index = static_cast<ASizeT>(i);
            planeNormals[index] = facetPlanes(facetCorners(vertices, facetIndices[index]));
        }
    }

    void facetIntersectionAt(
        const FacetSurface& surface, const Float4& planeNormal, const Float4& uvAndDistance, const RayCast& rayCast,
        const GeometryNode* const node, FacetIntersection& intersectionOut
    ) noexcept
    {
        const auto distance = zzzz(uvAndDistance);
        const auto vertex = rayCast.ray.origin + distance * rayCast.ray.direction;
        intersectionOut.msVertex = vertex;
        intersectionOut.vertex = vertex;

        // normalize3 of the plane's normal: its length is the surface's
        const auto surfaceNormal = planeNormal / wwww(surface.vAndNormalLength);
        intersectionOut.msSurfaceNormal = surfaceNormal;
        intersectionOut.surfaceNormal = surfaceNormal;

        // baryCenter of the corners' normals and, in w, their u, and of their v (in every lane): the surface keeps
        // the corners' differences
        const auto u = xxxx(uvAndDistance);
        const auto v = yyyy(uvAndDistance);
        const auto normalAndU = multiplyAdd(v, surface.toThird, multiplyAdd(u, surface.toSecond, surface.first));
        const auto& vs = surface.vAndNormalLength;
        const auto vAt = multiplyAdd(v, zzzz(vs), multiplyAdd(u, yyyy(vs), xxxx(vs)));
        intersectionOut.smoothedNormal = normalize3(normalAndU);
        intersectionOut.texCoords =
            xy_zw(blend<true, false, false, false>(vAt, wwww(normalAndU)), OneW<Float4>());
        intersectionOut.node = node;
    }
}
