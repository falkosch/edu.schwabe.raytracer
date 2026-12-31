#include "raytracing/geometry/forms/tree/tree_facets.h"
#include "../../../../stdafx.h"

#include "raytracing/common/lane_random.h"

#include <array>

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
                    facets.emplace_back(
                        Zero<UInt_32>(), corner + One<UInt_32>(),
                        (corner + One<UInt_32>()) % Around + One<UInt_32>()
                    );
                }
                return facets;
            }
            case LeafShape::Needle: return {UInt3(0, 1, 2)};
            }
            return {};
        }

        // The uses of a break's random numbers: one per splinter
        constexpr UInt_32 SplinterUse = 0x20000u;
        constexpr UInt_32 LongSplinterUse = 0x1ffffu;
        // How far the splinters reach at a broken end, in its radii: at random, few of them far, and more on one side
        constexpr auto Splinters = static_cast<Float>(1.8);
        constexpr auto LongSplinters = static_cast<Float>(1.6);

        // The use of the random number for where along the bark a stem's texture coordinates start, up to how many
        // girths on: else forks of one thickness would wear the same bark
        constexpr UInt_32 BarkUse = 0x1fffeu;
        constexpr auto BarkStarts = static_cast<Float>(16);

        // How uneven the lump of earth between the roots is: over some of its sides, and from one to the next
        constexpr auto EarthRoughness = static_cast<Float>(0.3);
        constexpr auto EarthGrain = static_cast<Float>(0.08);
        constexpr UInt_32 SidesPerLump = 4;

        // A level's stems, the place of each one's tube among the vertices and facets, and the directions around a ring
        struct Tubes
        {
            const TreeStems* stems;
            // Trunks: a ring more, below the ground
            bool trunks;
            std::vector<ASizeT> firstVertices;
            std::vector<ASizeT> firstFacets;
            // 8 sides at a time
            std::vector<Float8> cosines;
            std::vector<Float8> sines;

            Tubes(const TreeStems& stemsIn, const bool trunksIn, ASizeT& vertices, ASizeT& facets)
                : stems(&stemsIn), trunks(trunksIn)
            {
                const auto sides = stemsIn.getSides();
                firstVertices.reserve(stemsIn.getCount());
                firstFacets.reserve(stemsIn.getCount());
                for (auto stem = Zero<ASizeT>(); stem < stemsIn.getCount(); ++stem)
                {
                    firstVertices.push_back(vertices);
                    firstFacets.push_back(facets);
                    // (a broken end has no tip)
                    const auto broken = stemsIn.isBroken(stem);
                    const auto rings = ringsOf(stem);
                    vertices += rings * sides + (broken ? Zero<ASizeT>() : One<ASizeT>());
                    facets += (Two<ASizeT>() * rings - (broken ? Two<ASizeT>() : One<ASizeT>())) * sides;
                }
                const auto lanes = Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
                const auto perSide = Two<Float>() * Pi<Float>() / static_cast<Float>(sides);
                for (auto side = Zero<ASizeT>(); side < sides; side += Lanes)
                {
                    Float8 blockSines;
                    Float8 blockCosines;
                    sincos((Float8(static_cast<Float>(side)) + lanes) * Float8(perSide), blockSines, blockCosines);
                    sines.push_back(blockSines);
                    cosines.push_back(blockCosines);
                }
            }

            // Whether it goes on below its first ring
            [[nodiscard]] bool goesOn(const ASizeT stem) const noexcept
            {
                return trunks && stems->getBase(stem) != StemBase::Broken;
            }

            // How many rings its tube has, without the tip
            [[nodiscard]] ASizeT ringsOf(const ASizeT stem) const noexcept
            {
                return ASizeT{stems->getSegments()} + (goesOn(stem) ? One<ASizeT>() : Zero<ASizeT>());
            }
        };

        // The tube of one stem into its places among the vertices and facets
        void addTube(const Tubes& tubes, const ASizeT stem, TreeFacets& facets) noexcept
        {
            const auto& stems = *tubes.stems;
            const auto trunk = tubes.goesOn(stem);
            const auto firstVertex = tubes.firstVertices[stem];
            const auto firstFacet = tubes.firstFacets[stem];
            const auto& cosines = tubes.cosines;
            const auto& sines = tubes.sines;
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
            const auto root = stems.getBase(stem) == StemBase::Within
                                  ? start - stems.getDirections().one(stem) * depth
                                  : start - OneY<Float4>() * depth;
            auto last = trunk ? root : start;
            auto along = BarkStarts * x1(laneRandom(UInt8_32(stems.getSeeds()[stem]), BarkUse));
            auto alongBefore = along;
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
            if (stems.isBroken(stem))
            {
                return;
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

        // The cap over a broken end of a stem, of its wood, and as many splinters there (0: none, 1: as wood breaks):
        // the tube's ring moved along the stem
        void addBreak(
            const Tubes& tubes, const ASizeT stem, const bool atBase, const Float splinters, TreeFacets& facets
        )
        {
            const auto& stems = *tubes.stems;
            const auto sides = stems.getSides();
            const auto at = stem + (atBase ? Zero<ASizeT>() : stems.getStride() * stems.getSegments());
            const auto reach = splinters * stems.getRingRadii()[at];
            const auto outwards = stems.getDirections().one(at) * Float4(atBase ? NegativeOne<Float>() : One<Float>());
            const auto ring = tubes.firstVertices[stem]
                + (atBase ? Zero<ASizeT>() : (tubes.ringsOf(stem) - One<ASizeT>()) * sides);
            const auto seeds = UInt8_32(stems.getSeeds()[stem]);
            const auto longest = Two<Float>() * Pi<Float>() * laneRandom(seeds, LongSplinterUse)[Zero<ASizeT>()];
            const auto longCosine = Float8(vectorization::cos(longest));
            const auto longSine = Float8(vectorization::sin(longest));
            const auto center = static_cast<UInt_32>(facets.vertices.size());
            facets.vertices.push_back(stems.getPoints().one(at) + OneW<Float4>());
            for (auto side = Zero<UInt_32>(); side < sides; ++side)
            {
                const auto block = side / Lanes;
                const auto lane = side % Lanes;
                const auto towards = tubes.cosines[block] * longCosine + tubes.sines[block] * longSine;
                const auto far = reach * (Splinters * sqr(laneRandom(seeds, SplinterUse + side)[Zero<ASizeT>()])
                    + LongSplinters * sqr(max(towards[lane], Zero<Float>())));
                auto& corner = facets.vertices[ring + side];
                corner += outwards * Float4(far);
                // (a vertex of its own: the bark doesn't go around its edge)
                const auto edge = corner;
                facets.vertices.push_back(edge);
            }
            const auto place = [&tubes](const UInt_32 side)
            {
                return Float4(
                    Half<Float>() + Half<Float>() * tubes.cosines[side / Lanes][side % Lanes],
                    Half<Float>() + Half<Float>() * tubes.sines[side / Lanes][side % Lanes],
                    Zero<Float>(), Zero<Float>()
                );
            };
            const auto middle = Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>());
            for (auto side = Zero<UInt_32>(); side < sides; ++side)
            {
                const auto next = side + One<UInt_32>() == sides ? Zero<UInt_32>() : side + One<UInt_32>();
                const auto first = atBase ? next : side;
                const auto second = atBase ? side : next;
                facets.indices.emplace_back(center + One<UInt_32>() + first, center + One<UInt_32>() + second, center);
                facets.texCoords.push_back(FacetTexCoords4{place(first), place(second), middle});
            }
        }

        // The breaks of a level's stems
        void addBreaks(const Tubes& tubes, const Float splinters, TreeFacets& facets)
        {
            for (auto stem = Zero<ASizeT>(); stem < tubes.stems->getCount(); ++stem)
            {
                if (tubes.stems->getBase(stem) == StemBase::Broken)
                {
                    addBreak(tubes, stem, true, splinters, facets);
                }
                if (tubes.stems->isBroken(stem))
                {
                    addBreak(tubes, stem, false, splinters, facets);
                }
            }
        }

        // Makes the lump of earth uneven, once its tube is there
        void roughen(const Tubes& tubes, TreeFacets& facets) noexcept
        {
            const auto& stems = *tubes.stems;
            const auto sides = stems.getSides();
            for (auto ring = Zero<UInt_32>(); ring < stems.getSegments(); ++ring)
            {
                const auto middle = stems.getPoints().one(ring * stems.getStride());
                for (auto side = Zero<UInt_32>(); side < sides; ++side)
                {
                    auto& vertex = facets.vertices[tubes.firstVertices[0] + ASizeT{ring} * sides + side];
                    const auto random = [ring](const UInt_32 use)
                    {
                        return laneVariation(UInt8_32(ring), use)[Zero<ASizeT>()];
                    };
                    const auto lump = side / SidesPerLump;
                    const auto next = (lump + One<UInt_32>()) % (sides / SidesPerLump);
                    const auto within =
                        static_cast<Float>(side % SidesPerLump) / static_cast<Float>(SidesPerLump);
                    const auto uneven = One<Float>()
                        + EarthRoughness * mix(random(LongSplinterUse - lump), random(LongSplinterUse - next), within)
                        + EarthGrain * random(SplinterUse + side);
                    vertex = middle + (vertex - middle) * Float4(uneven);
                    vertex = blend<false, false, false, true>(vertex, OneW<Float4>());
                }
            }
        }

        // A bracket's rim in Float8 lanes: one corner more than segments, from one end at the bark to the other.
        // Halfway to it its upper side still has most of its height
        constexpr UInt_32 RimSegments = 6;
        constexpr UInt_32 RimCorners = RimSegments + 1;
        constexpr auto ShoulderReach = static_cast<Float>(0.62);
        constexpr auto ShoulderHeight = static_cast<Float>(0.72);
        // How far its lower side goes down at the bark, by its thickness
        constexpr auto Belly = static_cast<Float>(0.3);

        // The fungi on the trunks: each one's upper side around the middle, over a shoulder to the rim, and its lower
        // side with a rim of its own (a sharp edge)
        void addBrackets(const std::vector<TreeBracket>& brackets, TreeFacets& facets)
        {
            const auto lanes = Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
            const auto shares = lanes / Float8(static_cast<Float>(RimSegments));
            Float8 sines;
            Float8 cosines;
            sincos((shares - Half<Float8>()) * Float8(Pi<Float>()), sines, cosines);
            for (const auto& bracket : brackets)
            {
                const auto up = OneY<Float4>();
                const auto middles = Float3x8(convert<Float3>(bracket.middle));
                const auto outwards = Float3x8(convert<Float3>(bracket.outwards));
                const auto across = Float3x8(convert<Float3>(cross3(up, bracket.outwards)));
                const auto rim = (outwards * cosines + across * sines) * Float8(bracket.radius);
                const auto addRound = [&](const Float reach, const Float height)
                {
                    const auto points = middles + rim * Float8(reach);
                    std::array<Float4, Lanes> corners;
                    store(
                        Float4x8(points.soaX, points.soaY + Float8(height), points.soaZ, One<Float8>()),
                        corners.data()
                    );
                    facets.vertices.insert(facets.vertices.end(), corners.begin(), corners.begin() + RimCorners);
                };
                const auto top = static_cast<UInt_32>(facets.vertices.size());
                const auto shoulder = top + One<UInt_32>();
                const auto upperRim = shoulder + RimCorners;
                const auto lowerRim = upperRim + RimCorners;
                const auto bottom = lowerRim + RimCorners;
                facets.vertices.push_back(bracket.middle + up * Float4(bracket.thickness));
                addRound(ShoulderReach, ShoulderHeight * bracket.thickness);
                addRound(One<Float>(), Zero<Float>());
                addRound(One<Float>(), Zero<Float>());
                facets.vertices.push_back(bracket.middle - up * Float4(Belly * bracket.thickness));
                for (auto corner = Zero<UInt_32>(); corner < RimSegments; ++corner)
                {
                    const auto next = corner + One<UInt_32>();
                    const auto at = [&](const UInt_32 number, const Float out)
                    {
                        return Float4(shares[static_cast<ASizeT>(number)], out, Zero<Float>(), Zero<Float>());
                    };
                    const auto between = Float4(
                        (static_cast<Float>(corner) + Half<Float>()) / static_cast<Float>(RimSegments), Zero<Float>(),
                        Zero<Float>(), Zero<Float>()
                    );
                    const auto add = [&facets](const UInt3& indices, const Float4& a, const Float4& b, const Float4& c)
                    {
                        facets.indices.push_back(indices);
                        facets.texCoords.push_back(FacetTexCoords4{a, b, c});
                    };
                    add(
                        UInt3(top, shoulder + corner, shoulder + next),
                        between, at(corner, ShoulderReach), at(next, ShoulderReach)
                    );
                    add(
                        UInt3(shoulder + corner, upperRim + corner, upperRim + next),
                        at(corner, ShoulderReach), at(corner, One<Float>()), at(next, One<Float>())
                    );
                    add(
                        UInt3(shoulder + corner, upperRim + next, shoulder + next),
                        at(corner, ShoulderReach), at(next, One<Float>()), at(next, ShoulderReach)
                    );
                    add(
                        UInt3(bottom, lowerRim + next, lowerRim + corner),
                        between, at(next, One<Float>()), at(corner, One<Float>())
                    );
                }
            }
        }

        // The leaves' facets after all others
        void addLeaves(
            const TreeSkeleton& skeleton, const LeafShape shape, const Float width, const ASizeT firstVertex,
            const ASizeT firstFacet, TreeFacets& facets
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
                        const auto place = firstFacet + leaf * indices.size() + facet;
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
        facets.weathered = skeleton.weathered;
        auto vertices = Zero<ASizeT>();
        std::vector<Tubes> tubes;
        tubes.reserve(skeleton.levels.size() + One<ASizeT>());
        for (const auto& level : skeleton.levels)
        {
            tubes.emplace_back(level, &level == &skeleton.levels.front(), vertices, facets.barkFacets);
        }
        if (skeleton.roots)
        {
            tubes.emplace_back(*skeleton.roots, false, vertices, facets.barkFacets);
        }
        const auto resize = [&facets](const ASizeT vertexCount, const ASizeT facetCount)
        {
            facets.vertices.resize(vertexCount);
            facets.indices.resize(facetCount);
            facets.texCoords.resize(facetCount);
        };
        resize(vertices, facets.barkFacets);
        for (const auto& level : tubes)
        {
            const auto stems = static_cast<int>(level.stems->getCount());
#pragma omp parallel for if (stems > 64)
            for (auto stem = 0; stem < stems; ++stem)
            {
                addTube(level, static_cast<ASizeT>(stem), facets);
            }
        }
        for (const auto& level : tubes)
        {
            addBreaks(level, One<Float>(), facets);
        }
        facets.woodFacets = facets.indices.size() - facets.barkFacets;
        if (skeleton.earth)
        {
            auto earthVertices = facets.vertices.size();
            auto earthFacets = facets.indices.size();
            const Tubes earth(*skeleton.earth, false, earthVertices, earthFacets);
            resize(earthVertices, earthFacets);
            addTube(earth, Zero<ASizeT>(), facets);
            roughen(earth, facets);
            addBreaks(earth, Zero<Float>(), facets);
            facets.earthFacets = facets.indices.size() - facets.barkFacets - facets.woodFacets;
        }
        const auto firstFungus = facets.indices.size();
        addBrackets(skeleton.brackets, facets);
        facets.fungusFacets = facets.indices.size() - firstFungus;
        const auto firstVertex = facets.vertices.size();
        const auto firstFacet = facets.indices.size();
        resize(
            firstVertex + skeleton.leafCount * leafCorners(shape).size(),
            firstFacet + skeleton.leafCount * facetsPerLeaf(shape)
        );
        addLeaves(skeleton, shape, width, firstVertex, firstFacet, facets);
        facets.deadLeafFacets = skeleton.deadLeafCount * facetsPerLeaf(shape);
        return facets;
    }
}
