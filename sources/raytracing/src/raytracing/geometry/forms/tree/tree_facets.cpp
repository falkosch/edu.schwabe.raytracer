#include "raytracing/geometry/forms/tree/tree_facets.h"
#include "../../../../stdafx.h"

#include <array>
#include <span>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = Float8::SIZE;

        // How deep a trunk goes into the ground, in its radii there: on a slope of 45 degrees no gap opens
        constexpr auto RootDepth = static_cast<Float>(1.5);

        // How far up the sides of an oval leaf fold, in halves of its width
        constexpr auto Fold = static_cast<Float>(0.3);

        // A corner of a leaf: across it in halves of its width, along it in its length, up in halves of its width
        struct LeafCorner
        {
            Float across;
            Float along;
            Float up;
        };

        [[nodiscard]] std::vector<LeafCorner> leafCorners(const LeafShape shape)
        {
            const auto corner = [](const double across, const double along, const double up = 0.0)
            {
                return LeafCorner{static_cast<Float>(across), static_cast<Float>(along), static_cast<Float>(up)};
            };
            switch (shape)
            {
            case LeafShape::Oval:
                return {
                    corner(0, 0), {One<Float>(), static_cast<Float>(0.35), Fold},
                    {static_cast<Float>(0.8), static_cast<Float>(0.7), Fold}, corner(0, 1),
                    {static_cast<Float>(-0.8), static_cast<Float>(0.7), Fold},
                    {NegativeOne<Float>(), static_cast<Float>(0.35), Fold}
                };
            case LeafShape::Lobed:
                // around its middle, which comes first
                return {
                    corner(0, 0.35), corner(0, 0), corner(1, 0.22), corner(0.45, 0.42), corner(0.85, 0.72),
                    corner(0.3, 0.66), corner(0, 1), corner(-0.3, 0.66), corner(-0.85, 0.72), corner(-0.45, 0.42),
                    corner(-1, 0.22)
                };
            case LeafShape::Needle: return {corner(-1, 0), corner(1, 0), corner(0, 1)};
            }
            return {};
        }

        // Counterclockwise seen from its upper side, to which its right side lies at across above 0
        [[nodiscard]] std::vector<UInt3> leafIndices(const LeafShape shape)
        {
            switch (shape)
            {
            case LeafShape::Oval: return {UInt3(0, 1, 2), UInt3(0, 2, 3), UInt3(0, 3, 4), UInt3(0, 4, 5)};
            case LeafShape::Lobed:
            {
                std::vector<UInt3> facets;
                constexpr UInt_32 Around = 10;
                for (auto corner = Zero<UInt_32>(); corner < Around; ++corner)
                {
                    facets.emplace_back(0u, corner + 1u, (corner + 1u) % Around + 1u);
                }
                return facets;
            }
            case LeafShape::Needle: return {UInt3(0, 1, 2)};
            }
            return {};
        }

        [[nodiscard]] ASizeT verticesPerStem(const TreeStems& stems, const bool trunk) noexcept
        {
            return (ASizeT{stems.getSegments()} + (trunk ? One<ASizeT>() : Zero<ASizeT>())) * stems.getSides()
                + One<ASizeT>();
        }

        // The tube of one stem into its places among the vertices and facets
        void addTube(
            const TreeStems& stems, const ASizeT stem, const bool trunk, const ASizeT firstVertex,
            const ASizeT firstFacet, const std::span<const Float8> cosines, const std::span<const Float8> sines,
            TreeFacets& facets
        ) noexcept
        {
            const auto sides = stems.getSides();
            const auto stride = stems.getStride();
            const auto perSide = One<Float>() / static_cast<Float>(sides);
            const auto rings = stems.getSegments() + (trunk ? One<UInt_32>() : Zero<UInt_32>());
            const auto baseRadius = stems.getRingRadii()[stem];
            const auto perLength = One<Float>() / (Two<Float>() * Pi<Float>() * baseRadius);
            auto* vertex = facets.vertices.data() + firstVertex;
            auto* index = facets.indices.data() + firstFacet;
            auto* texCoord = facets.texCoords.data() + firstFacet;

            const auto start = stems.getPoints().one(stem);
            // the ring below the ground, or within the stem that this one forked from
            const auto depth = Float4(RootDepth * baseRadius);
            const auto root = stems.getStarts()[stem] > Zero<Float>()
                                  ? start - stems.getDirections().one(stem) * depth
                                  : start - OneY<Float4>() * depth;
            auto last = trunk ? root : start;
            auto along = Zero<Float>();
            auto alongBefore = Zero<Float>();
            for (auto ring = Zero<UInt_32>(); ring < rings; ++ring)
            {
                const auto below = trunk && ring == Zero<UInt_32>();
                const auto at = stem + stride * (trunk && !below ? ring - One<UInt_32>() : ring);
                const auto middle = below ? root : stems.getPoints().one(at);
                alongBefore = along;
                along += length3(middle - last) * perLength;
                last = middle;
                const auto direction = stems.getDirections().one(at);
                const auto upper = stems.getUppers().one(at);
                const auto radius = Float8(stems.getRingRadii()[at]);
                const auto middles = Float3x8(convert<Float3>(middle));
                const auto uppers = Float3x8(convert<Float3>(upper));
                const auto across = Float3x8(convert<Float3>(cross3(direction, upper)));
                for (auto side = Zero<ASizeT>(); side < sides; side += Lanes)
                {
                    const auto points =
                        middles + (uppers * cosines[side / Lanes] + across * sines[side / Lanes]) * radius;
                    std::array<Float4, Lanes> corners;
                    store(Float4x8(points.soaX, points.soaY, points.soaZ, One<Float8>()), corners.data());
                    std::copy_n(corners.begin(), min(sides - side, Lanes), vertex + side);
                }
                if (ring > Zero<UInt_32>())
                {
                    const auto low = static_cast<UInt_32>(firstVertex) + (ring - One<UInt_32>()) * sides;
                    const auto high = low + sides;
                    for (auto side = Zero<UInt_32>(); side < sides; ++side)
                    {
                        const auto next = side + One<UInt_32>() == sides ? Zero<UInt_32>() : side + One<UInt_32>();
                        const auto u = static_cast<Float>(side) * perSide;
                        const Float4 a(u, alongBefore, Zero<Float>(), Zero<Float>());
                        const Float4 b(u + perSide, alongBefore, Zero<Float>(), Zero<Float>());
                        const Float4 c(u + perSide, along, Zero<Float>(), Zero<Float>());
                        const Float4 d(u, along, Zero<Float>(), Zero<Float>());
                        *index++ = UInt3(low + side, low + next, high + next);
                        *texCoord++ = FacetTexCoords4{a, b, c};
                        *index++ = UInt3(low + side, high + next, high + side);
                        *texCoord++ = FacetTexCoords4{a, c, d};
                    }
                }
                vertex += sides;
            }
            // the tip
            const auto tip = stems.getPoints().one(stem + stride * stems.getSegments());
            const auto tipAlong = along + length3(tip - last) * perLength;
            *vertex = tip + OneW<Float4>();
            const auto tipVertex = static_cast<UInt_32>(firstVertex) + rings * sides;
            const auto low = tipVertex - sides;
            for (auto side = Zero<UInt_32>(); side < sides; ++side)
            {
                const auto next = side + One<UInt_32>() == sides ? Zero<UInt_32>() : side + One<UInt_32>();
                const auto u = static_cast<Float>(side) * perSide;
                *index++ = UInt3(low + side, low + next, tipVertex);
                *texCoord++ = FacetTexCoords4{
                    Float4(u, along, Zero<Float>(), Zero<Float>()),
                    Float4(u + perSide, along, Zero<Float>(), Zero<Float>()),
                    Float4(u + Half<Float>() * perSide, tipAlong, Zero<Float>(), Zero<Float>())
                };
            }
        }

        // The leaves' facets after those of the stems
        void addLeaves(
            const TreeSkeleton& skeleton, const LeafShape shape, const Float width, const ASizeT firstVertex,
            TreeFacets& facets
        )
        {
            const auto corners = leafCorners(shape);
            const auto indices = leafIndices(shape);
            std::vector<FacetTexCoords4> texCoords;
            for (const auto& facet : indices)
            {
                const auto place = [&corners](const UInt corner)
                {
                    const auto& at = corners[corner];
                    return Float4(Half<Float>() + Half<Float>() * at.across, at.along, Zero<Float>(), Zero<Float>());
                };
                texCoords.push_back(FacetTexCoords4{place(x(facet)), place(y(facet)), place(z(facet))});
            }
            const auto blocks = static_cast<int>((skeleton.leafCount + Lanes - One<ASizeT>()) / Lanes);
#pragma omp parallel for if (blocks > 16)
            for (auto block = 0; block < blocks; ++block)
            {
                const auto first = static_cast<ASizeT>(block) * Lanes;
                const auto count = min(skeleton.leafCount - first, Lanes);
                const auto base = skeleton.leafPoints.at(first);
                const auto direction = skeleton.leafDirections.at(first);
                const auto normal = skeleton.leafNormals.at(first);
                const auto length = Float8(skeleton.leafSizes.data() + first);
                const auto half = length * Float8(Half<Float>() * width);
                const auto right = cross(direction, normal);
                for (auto corner = Zero<ASizeT>(); corner < corners.size(); ++corner)
                {
                    const auto& at = corners[corner];
                    const auto points = base + direction * (length * Float8(at.along))
                        + right * (half * Float8(at.across)) + normal * (half * Float8(at.up));
                    std::array<Float4, Lanes> places;
                    store(Float4x8(points.soaX, points.soaY, points.soaZ, One<Float8>()), places.data());
                    for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                    {
                        facets.vertices[firstVertex + (first + lane) * corners.size() + corner] = places[lane];
                    }
                }
                for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                {
                    const auto leaf = first + lane;
                    const auto offset = UInt3(static_cast<UInt_32>(firstVertex + leaf * corners.size()));
                    for (auto facet = Zero<ASizeT>(); facet < indices.size(); ++facet)
                    {
                        const auto place = facets.barkFacets + leaf * indices.size() + facet;
                        facets.indices[place] = indices[facet] + offset;
                        facets.texCoords[place] = texCoords[facet];
                    }
                }
            }
        }
    }

    TreeFacets treeFacets(const TreeSkeleton& skeleton, const LeafShape shape, const Float width)
    {
        TreeFacets facets;
        auto vertices = Zero<ASizeT>();
        for (const auto& level : skeleton.levels)
        {
            const auto trunk = &level == &skeleton.levels.front();
            vertices += level.getCount() * verticesPerStem(level, trunk);
            facets.barkFacets += level.getCount() * facetsPerStem(level.getSegments(), level.getSides(), trunk);
        }
        const auto leafVertices = vertices;
        facets.vertices.resize(vertices + skeleton.leafCount * leafCorners(shape).size());
        facets.indices.resize(facets.barkFacets + skeleton.leafCount * facetsPerLeaf(shape));
        facets.texCoords.resize(facets.indices.size());

        const auto lanes = Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
        auto firstVertex = Zero<ASizeT>();
        auto firstFacet = Zero<ASizeT>();
        for (const auto& level : skeleton.levels)
        {
            const auto trunk = &level == &skeleton.levels.front();
            // the directions around a ring, 8 sides at a time
            std::vector<Float8> cosines;
            std::vector<Float8> sines;
            const auto perSide = Two<Float>() * Pi<Float>() / static_cast<Float>(level.getSides());
            for (auto side = Zero<ASizeT>(); side < level.getSides(); side += Lanes)
            {
                Float8 blockSines;
                Float8 blockCosines;
                sincos((Float8(static_cast<Float>(side)) + lanes) * Float8(perSide), blockSines, blockCosines);
                sines.push_back(blockSines);
                cosines.push_back(blockCosines);
            }
            const auto perStem = facetsPerStem(level.getSegments(), level.getSides(), trunk);
            const auto stemVertices = verticesPerStem(level, trunk);
            const auto stems = static_cast<int>(level.getCount());
#pragma omp parallel for if (stems > 64)
            for (auto stem = 0; stem < stems; ++stem)
            {
                const auto index = static_cast<ASizeT>(stem);
                addTube(
                    level, index, trunk, firstVertex + index * stemVertices, firstFacet + index * perStem, cosines,
                    sines, facets
                );
            }
            firstVertex += level.getCount() * stemVertices;
            firstFacet += level.getCount() * perStem;
        }
        addLeaves(skeleton, shape, width, leafVertices, facets);
        return facets;
    }
}
