#include "raytracing/geometry/forms/meshes/compute_tangents.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/facets.h"

#include <algorithm>
#include <cstdint>

namespace raytracer
{
    namespace
    {
        // A facet's corner by its number: 3 per facet, in their order
        using CornerNumber = std::uint32_t;

        [[nodiscard]] constexpr CornerNumber cornerOf(const ASizeT facet, const ASizeT corner) noexcept
        {
            return static_cast<CornerNumber>(3 * facet + corner);
        }

        // What makes corners at one position the same vertex: the normal with u in w, and v (in every lane)
        struct CornerValues
        {
            Float4 normalAndU;
            Float4 v;
        };

        [[nodiscard]] CornerValues valuesOf(const FacetSurface& surface, const ASizeT corner) noexcept
        {
            const auto& vs = surface.vAndNormalLength;
            switch (corner)
            {
            case 0: return {surface.first, xxxx(vs)};
            case 1: return {surface.first + surface.toSecond, xxxx(vs) + yyyy(vs)};
            default: return {surface.first + surface.toThird, xxxx(vs) + zzzz(vs)};
            }
        }

        // Equal within the rounding of the surfaces' differences
        [[nodiscard]] bool sameVertex(const CornerValues& a, const CornerValues& b) noexcept
        {
            const auto rounding = Float4(static_cast<Float>(8) * Epsilon<Float>());
            const auto near = (abs(a.normalAndU - b.normalAndU) <= rounding * (abs(a.normalAndU) + One<Float4>()))
                & (abs(a.v - b.v) <= rounding * (abs(a.v) + One<Float4>()));
            return allTrue(near);
        }

        // For each corner the number of the first corner that is the same vertex
        [[nodiscard]] std::vector<CornerNumber> weldedCorners(
            const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices,
            const std::vector<FacetSurface>& surfaces
        )
        {
            // the corners sorted by their position's number (counted, each position's in their order)
            const auto positions = positionNumbers(vertices);
            const auto cornerCount = 3 * facetIndices.size();
            std::vector<std::uint32_t> positionOf(cornerCount);
            std::vector<std::uint32_t> starts(vertices.size() + One<ASizeT>());
            for (auto facet = Zero<ASizeT>(); facet < facetIndices.size(); ++facet)
            {
                const auto& indices = facetIndices[facet];
                positionOf[cornerOf(facet, 0)] = positions[x(indices)];
                positionOf[cornerOf(facet, 1)] = positions[y(indices)];
                positionOf[cornerOf(facet, 2)] = positions[z(indices)];
            }
            for (const auto position : positionOf)
            {
                ++starts[position + One<ASizeT>()];
            }
            for (auto i = One<ASizeT>(); i < starts.size(); ++i)
            {
                starts[i] += starts[i - One<ASizeT>()];
            }
            auto next = starts;
            std::vector<CornerNumber> sorted(cornerCount);
            for (auto corner = Zero<ASizeT>(); corner < cornerCount; ++corner)
            {
                sorted[next[positionOf[corner]]++] = static_cast<CornerNumber>(corner);
            }

            std::vector<CornerNumber> welded(cornerCount);
#pragma omp parallel for schedule(dynamic, 1024)
            for (auto p = int{0}; p < static_cast<int>(vertices.size()); ++p)
            {
                const auto begin = starts[static_cast<ASizeT>(p)];
                const auto end = starts[static_cast<ASizeT>(p) + One<ASizeT>()];
                // against the vertices found so far: a position has a few of them
                for (auto i = begin; i < end; ++i)
                {
                    const auto corner = sorted[i];
                    const auto values = valuesOf(surfaces[corner / 3], corner % 3);
                    welded[corner] = corner;
                    for (auto j = begin; j < i; ++j)
                    {
                        if (const auto earlier = sorted[j]; welded[earlier] == earlier
                            && sameVertex(valuesOf(surfaces[earlier / 3], earlier % 3), values))
                        {
                            welded[corner] = earlier;
                            break;
                        }
                    }
                }
            }
            return welded;
        }

        // The corners in groups that share their tangent, as a union-find whose roots are the groups' first corners
        class CornerGroups
        {
        public:
            explicit CornerGroups(const ASizeT count) : parents(count)
            {
                for (auto i = Zero<ASizeT>(); i < count; ++i)
                {
                    parents[i] = static_cast<CornerNumber>(i);
                }
            }

            void join(const CornerNumber a, const CornerNumber b) noexcept
            {
                const auto rootA = rootOf(a);
                const auto rootB = rootOf(b);
                parents[std::max(rootA, rootB)] = std::min(rootA, rootB);
            }

            // Each corner's root: a parent comes before its children
            [[nodiscard]] std::vector<CornerNumber> roots() &&
            {
                for (auto& parent : parents)
                {
                    parent = parents[parent];
                }
                return std::move(parents);
            }

        private:
            std::vector<CornerNumber> parents;

            [[nodiscard]] CornerNumber rootOf(CornerNumber corner) noexcept
            {
                while (parents[corner] != corner)
                {
                    parents[corner] = parents[parents[corner]];
                    corner = parents[corner];
                }
                return corner;
            }
        };

        // A facet's edge between two welded vertices, by the corner it starts at
        struct Edge
        {
            std::uint64_t vertices;
            CornerNumber corner;
            bool forwards;
        };

        // The groups of corners: joined where two facets of the same side run along an edge in opposite directions
        [[nodiscard]] std::vector<CornerNumber> tangentGroups(
            const std::vector<CornerNumber>& welded, const std::vector<FacetTangents>& facets
        )
        {
            std::vector<Edge> edges;
            edges.reserve(welded.size());
            for (auto facet = Zero<ASizeT>(); facet < facets.size(); ++facet)
            {
                if (w(facets[facet].first) == Zero<Float>())
                {
                    continue;
                }
                for (auto corner = Zero<ASizeT>(); corner < 3; ++corner)
                {
                    const std::uint64_t from = welded[cornerOf(facet, corner)];
                    const std::uint64_t to = welded[cornerOf(facet, (corner + 1) % 3)];
                    edges.push_back(
                        {std::min(from, to) << 32 | std::max(from, to), cornerOf(facet, corner), from < to}
                    );
                }
            }
            std::ranges::sort(edges, [](const Edge& a, const Edge& b)
            {
                return a.vertices != b.vertices ? a.vertices < b.vertices : a.corner < b.corner;
            });

            CornerGroups groups(welded.size());
            const auto endOf = [](const CornerNumber start) { return start - start % 3 + (start + 1) % 3; };
            const auto sideOf = [&facets](const CornerNumber corner) { return w(facets[corner / 3].first); };
            std::vector<bool> taken(edges.size());
            for (auto i = Zero<ASizeT>(); i < edges.size(); ++i)
            {
                if (taken[i])
                {
                    continue;
                }
                // the first facet on the edge's other side that has no neighbour there yet
                for (auto j = i + One<ASizeT>(); j < edges.size() && edges[j].vertices == edges[i].vertices; ++j)
                {
                    if (taken[j] || edges[j].forwards == edges[i].forwards)
                    {
                        continue;
                    }
                    taken[j] = true;
                    if (sideOf(edges[i].corner) == sideOf(edges[j].corner))
                    {
                        groups.join(edges[i].corner, endOf(edges[j].corner));
                        groups.join(endOf(edges[i].corner), edges[j].corner);
                    }
                    break;
                }
            }
            return std::move(groups).roots();
        }

        // A facet's part in its corners' tangents, each its direction of u made perpendicular to the corner's normal
        // times the facet's angle there, with its side
        [[nodiscard]] FacetTangents weightedTangents(const Facet& facet, const FacetSurface& surface) noexcept
        {
            const auto edge1 = facet.v1 - facet.v0;
            const auto edge2 = facet.v2 - facet.v0;
            const auto& vs = surface.vAndNormalLength;
            const auto area = w(surface.toSecond) * z(vs) - w(surface.toThird) * y(vs);
            if (!(vectorization::abs(area) > Zero<Float>()))
            {
                return {};
            }
            // by the area's sign alone: divided by it, a small facet's direction would lose its digits
            const auto side = area < Zero<Float>() ? NegativeOne<Float>() : One<Float>();
            const auto alongU = (edge1 * zzzz(vs) - edge2 * yyyy(vs)) * Float4(side);

            // the three corners in lanes: the edges to the next and the previous corner, within the plane of the normal
            const Float3 cornerNormals[] = {
                convert<Float3>(surface.first), convert<Float3>(surface.first + surface.toSecond),
                convert<Float3>(surface.first + surface.toThird), convert<Float3>(surface.first)
            };
            const Float3 nextEdges[] = {
                convert<Float3>(edge1), convert<Float3>(facet.v2 - facet.v1), convert<Float3>(-edge2),
                convert<Float3>(edge1)
            };
            const Float3 previousEdges[] = {
                convert<Float3>(edge2), convert<Float3>(-edge1), convert<Float3>(facet.v1 - facet.v2),
                convert<Float3>(edge2)
            };
            const auto normals = Float3x4(cornerNormals);
            const auto withinPlane = [&normals](const Float3x4& v) { return v - normals * dot(normals, v); };
            const auto toNext = withinPlane(Float3x4(nextEdges));
            const auto toPrevious = withinPlane(Float3x4(previousEdges));
            const auto angles = atan2(dot(toNext, toPrevious), length(cross(toNext, toPrevious)));

            const auto directions = withinPlane(Float3x4(convert<Float3>(alongU)));
            const auto lengths = length(directions);
            // none where the direction lies along the corner's normal
            const auto weights = select(lengths > Zero<Float4>(), angles / lengths, Zero<Float4>());
            const auto weighted = directions * weights;

            FacetTangents tangents;
            tangents.first = convert<Float4>(aos<0>(weighted), side);
            tangents.toSecond = convert<Float4>(aos<1>(weighted), Zero<Float>());
            tangents.toThird = convert<Float4>(aos<2>(weighted), Zero<Float>());
            return tangents;
        }
    }

    std::vector<FacetTangents> computeTangents(
        const std::vector<Float4>& vertices, const std::vector<UInt3>& facetIndices,
        const std::vector<FacetSurface>& surfaces
    )
    {
        const auto count = static_cast<int>(facetIndices.size());
        std::vector<FacetTangents> tangents(facetIndices.size());
#pragma omp parallel for
        for (auto i = int{0}; i < count; ++i)
        {
            const auto facet = static_cast<ASizeT>(i);
            tangents[facet] = weightedTangents(facetCorners(vertices, facetIndices[facet]), surfaces[facet]);
        }

        // the groups' sums, one facet after the other: their rounding doesn't depend on the threads
        const auto groups = tangentGroups(weldedCorners(vertices, facetIndices, surfaces), tangents);
        std::vector<Float4> sums(groups.size(), Zero<Float4>());
        for (auto facet = Zero<ASizeT>(); facet < tangents.size(); ++facet)
        {
            sums[groups[cornerOf(facet, 0)]] += tangents[facet].first;
            sums[groups[cornerOf(facet, 1)]] += tangents[facet].toSecond;
            sums[groups[cornerOf(facet, 2)]] += tangents[facet].toThird;
        }

#pragma omp parallel for
        for (auto i = int{0}; i < count; ++i)
        {
            const auto facet = static_cast<ASizeT>(i);
            const auto side = w(tangents[facet].first);
            if (side == Zero<Float>())
            {
                continue;
            }
            const auto cornerTangent = [&](const ASizeT corner)
            {
                const auto sum = zeroW(sums[groups[cornerOf(facet, corner)]]);
                const auto squared = dot3v(sum, sum);
                return select(squared > Zero<Float4>(), sum / sqrt(squared), Zero<Float4>());
            };
            tangents[facet] = FacetTangents(cornerTangent(0), cornerTangent(1), cornerTangent(2), side);
        }
        return tangents;
    }
}
