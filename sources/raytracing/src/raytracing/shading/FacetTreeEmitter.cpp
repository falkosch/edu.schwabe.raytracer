#include "raytracing/shading/FacetTreeEmitter.h"
#include "../../stdafx.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <numeric>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // the smallest squared distance and area divided by
        constexpr auto Tiny = static_cast<Float>(1e-12);

        // the most facets a tree takes
        constexpr ASizeT MostFacets = ASizeT{1} << 24;

        // The bins along an axis that a range of facets is split between, and the splits by the cost before the ranges
        // are halved (a tree that deep is no better than a balanced one)
        constexpr ASizeT Bins = 16;
        constexpr ASizeT MostCostSplits = 48;

        // A facet whose longer edge is longer than this share of its distance is near: its points are spread over its
        // solid angle, where points spread over its area would light the point very unevenly
        const auto NearReach = Half<Float>();

        // The share of the best a node's facets may bring that it counts as at least
        constexpr auto BoundShare = static_cast<Float>(0.05);

        // The least squared distance of a facet for its weight in its leaf, per its longer edge's square
        constexpr auto NearestSquared = static_cast<Float>(0.0625);

        // The share of a facet's highest corner over the horizon that its height counts as at least
        constexpr auto HorizonShare = static_cast<Float>(0.25);

        // How near a node's box is for its size, its radius per its distance squared, from where a view takes the
        // node's children in its place
        constexpr auto SplitNearness = static_cast<Float>(0.25);

        // What a range of facets takes: their box, their area, and the cone of their normals (its axis and half angle,
        // pi for all directions)
        struct Bounds
        {
            Float4 minimum{Float4(std::numeric_limits<Float>::max())};
            Float4 maximum{Float4(std::numeric_limits<Float>::lowest())};
            Float4 axis{Zero<Float4>()};
            Float angle{Zero<Float>()};
            Float area{Zero<Float>()};
            // the facets' areas as seen along the axes, and against them
            Float4 along{Zero<Float4>()};
            Float4 against{Zero<Float4>()};
        };

        [[nodiscard]] Bounds boundsOf(const FacetEmitter::Facet& facet) noexcept
        {
            const auto second = facet.corner + facet.firstEdge;
            const auto third = facet.corner + facet.secondEdge;
            const auto seen = facet.normal * Float4(facet.area);
            return {
                min(facet.corner, min(second, third)), max(facet.corner, max(second, third)), facet.normal,
                Zero<Float>(), facet.area, max(seen, Zero<Float4>()), max(-seen, Zero<Float4>())
            };
        }

        // The cone that holds both (Conty Estevez and Kulla's algorithm 1)
        void mergeCones(Bounds& into, const Bounds& other) noexcept
        {
            const auto* wide = &into;
            const auto* narrow = &other;
            if (narrow->angle > wide->angle)
            {
                std::swap(wide, narrow);
            }
            const auto cosine = clamp(dot3(wide->axis, narrow->axis), NegativeOne<Float>(), One<Float>());
            const auto between = std::acos(cosine);
            if (min(between + narrow->angle, Pi<Float>()) <= wide->angle)
            {
                into.axis = wide->axis;
                into.angle = wide->angle;
                return;
            }
            const auto angle = Half<Float>() * (wide->angle + between + narrow->angle);
            // the wide one's axis turned towards the narrow one's
            const auto across = narrow->axis - wide->axis * Float4(cosine);
            const auto acrossLength = length3(across);
            if (!(angle < Pi<Float>()) || !(acrossLength > static_cast<Float>(1e-6)))
            {
                into.axis = wide->axis;
                into.angle = Pi<Float>();
                return;
            }
            const auto turn = angle - wide->angle;
            const auto axis =
                wide->axis * Float4(std::cos(turn)) + across * Float4(std::sin(turn) / acrossLength);
            into.axis = normalize3(axis);
            into.angle = angle;
        }

        void merge(Bounds& into, const Bounds& other) noexcept
        {
            if (!(other.area > Zero<Float>()))
            {
                return;
            }
            if (!(into.area > Zero<Float>()))
            {
                into = other;
                return;
            }
            into.minimum = min(into.minimum, other.minimum);
            into.maximum = max(into.maximum, other.maximum);
            mergeCones(into, other);
            into.area += other.area;
            into.along += other.along;
            into.against += other.against;
        }

        // What a range costs the samples (the surface area orientation heuristic): its area, the measure of the
        // directions its facets light (a cone of the half angle, each direction's light spread by a right angle) and
        // its box's surface
        [[nodiscard]] Float costOf(const Bounds& bounds) noexcept
        {
            if (!(bounds.area > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto angle = bounds.angle;
            const auto spread = min(angle + Half<Float>() * Pi<Float>(), Pi<Float>());
            const auto measure = Two<Float>() * Pi<Float>() * (One<Float>() - std::cos(angle))
                + Half<Float>() * Pi<Float>()
                    * (Two<Float>() * spread * std::sin(angle) - std::cos(angle - Two<Float>() * spread)
                       - Two<Float>() * angle * std::sin(angle) + std::cos(angle));
            const auto size = max(bounds.maximum - bounds.minimum, Zero<Float4>());
            const auto surface = x(size) * y(size) + y(size) * z(size) + z(size) * x(size);
            // a flat range still has a size
            return bounds.area * measure * (surface + static_cast<Float>(1e-3) * dot3(size, size) + Tiny);
        }

        // Builds the tree: the facets' order by their ranges, the ranges' bounds from the leaves up
        struct Builder
        {
            const std::vector<FacetEmitter::Facet>& facets;
            std::vector<Bounds> facetBounds;
            std::vector<Float4> centers;
            std::vector<UInt_32> order;
            FacetTreeEmitter& tree;

            Builder(const std::vector<FacetEmitter::Facet>& emitterFacets, FacetTreeEmitter& into)
                : facets(emitterFacets), order(emitterFacets.size()), tree(into)
            {
                facetBounds.reserve(facets.size());
                centers.reserve(facets.size());
                for (const auto& facet : facets)
                {
                    facetBounds.push_back(boundsOf(facet));
                    centers.push_back(Half<Float4>() * (facetBounds.back().minimum + facetBounds.back().maximum));
                }
                std::iota(order.begin(), order.end(), Zero<UInt_32>());
            }

            [[nodiscard]] Bounds boundsOfRange(const ASizeT first, const ASizeT last) const noexcept
            {
                Bounds bounds;
                for (auto index = first; index < last; ++index)
                {
                    merge(bounds, facetBounds[order[index]]);
                }
                return bounds;
            }

            // Where the range splits in two: by the least cost of both parts among the bins along each axis, or in
            // halves along its longest axis
            [[nodiscard]] ASizeT split(const ASizeT first, const ASizeT last, const ASizeT costSplits)
            {
                auto lowest = Float4(std::numeric_limits<Float>::max());
                auto highest = Float4(std::numeric_limits<Float>::lowest());
                for (auto index = first; index < last; ++index)
                {
                    lowest = min(lowest, centers[order[index]]);
                    highest = max(highest, centers[order[index]]);
                }
                const auto extent = highest - lowest;
                const auto along = [](const Float4& value, const ASizeT axis)
                {
                    return axis == Zero<ASizeT>() ? x(value) : axis == One<ASizeT>() ? y(value) : z(value);
                };
                const Float lows[] = {x(lowest), y(lowest), z(lowest)};
                const Float extents[] = {x(extent), y(extent), z(extent)};
                const auto centerAlong = [&](const UInt_32 facet, const ASizeT axis)
                {
                    return along(centers[facet], axis);
                };

                auto bestCost = std::numeric_limits<Float>::max();
                auto bestAxis = ASizeT{3};
                auto bestBin = Zero<ASizeT>();
                for (auto axis = Zero<ASizeT>(); axis < 3 && costSplits < MostCostSplits; ++axis)
                {
                    if (!(extents[axis] > Zero<Float>()))
                    {
                        continue;
                    }
                    Bounds bins[Bins];
                    const auto perBin = static_cast<Float>(Bins) / extents[axis];
                    for (auto index = first; index < last; ++index)
                    {
                        const auto facet = order[index];
                        const auto bin = min(
                            static_cast<ASizeT>((centerAlong(facet, axis) - lows[axis]) * perBin), Bins - One<ASizeT>()
                        );
                        merge(bins[bin], facetBounds[facet]);
                    }
                    Float costsBelow[Bins];
                    Bounds below;
                    for (auto bin = Zero<ASizeT>(); bin < Bins; ++bin)
                    {
                        merge(below, bins[bin]);
                        costsBelow[bin] = costOf(below);
                    }
                    Bounds above;
                    for (auto bin = Bins - One<ASizeT>(); bin > Zero<ASizeT>(); --bin)
                    {
                        merge(above, bins[bin]);
                        if (!(above.area > Zero<Float>()) || !(costsBelow[bin - One<ASizeT>()] > Zero<Float>()))
                        {
                            continue;
                        }
                        if (const auto cost = costsBelow[bin - One<ASizeT>()] + costOf(above); cost < bestCost)
                        {
                            bestCost = cost;
                            bestAxis = axis;
                            bestBin = bin;
                        }
                    }
                }
                const auto begin = order.begin() + static_cast<std::ptrdiff_t>(first);
                const auto end = order.begin() + static_cast<std::ptrdiff_t>(last);
                if (bestAxis < 3)
                {
                    const auto perBin = static_cast<Float>(Bins) / extents[bestAxis];
                    const auto middle = std::partition(
                        begin, end,
                        [&](const UInt_32 facet)
                        {
                            return min(
                                       static_cast<ASizeT>((centerAlong(facet, bestAxis) - lows[bestAxis]) * perBin),
                                       Bins - One<ASizeT>()
                                   )
                                < bestBin;
                        }
                    );
                    if (middle != begin && middle != end)
                    {
                        return static_cast<ASizeT>(middle - order.begin());
                    }
                }
                // in halves along the longest axis
                const auto longest = extents[0] >= extents[1] && extents[0] >= extents[2] ? Zero<ASizeT>()
                    : extents[1] >= extents[2]                                              ? One<ASizeT>()
                                                                                            : Two<ASizeT>();
                const auto half = begin + static_cast<std::ptrdiff_t>((last - first) / 2);
                std::nth_element(
                    begin, half, end,
                    [&](const UInt_32 left, const UInt_32 right)
                    {
                        return centerAlong(left, longest) < centerAlong(right, longest);
                    }
                );
                return static_cast<ASizeT>(half - order.begin());
            }

            // The up to 8 ranges a range's node has as its children: split in two up to three times over, leaves whole
            void childRanges(
                const ASizeT first, const ASizeT last, const ASizeT levels, const ASizeT costSplits,
                std::pair<ASizeT, ASizeT> (&ranges)[Lanes], ASizeT& count
            )
            {
                if (levels == Zero<ASizeT>() || last - first <= Lanes)
                {
                    ranges[count++] = {first, last};
                    return;
                }
                const auto middle = split(first, last, costSplits);
                childRanges(first, middle, levels - One<ASizeT>(), costSplits + One<ASizeT>(), ranges, count);
                childRanges(middle, last, levels - One<ASizeT>(), costSplits + One<ASizeT>(), ranges, count);
            }

            // The node or the leaf of a range: its link, and its bounds
            [[nodiscard]] UInt_32 build(const ASizeT first, const ASizeT last, const ASizeT costSplits, Bounds& bounds)
            {
                if (last - first <= Lanes)
                {
                    FacetEmitter::Facet leaf[Lanes]{};
                    for (auto index = first; index < last; ++index)
                    {
                        leaf[index - first] = facets[order[index]];
                    }
                    bounds = boundsOfRange(first, last);
                    tree.blocks.push_back(FacetEmitter::blockOf(leaf, last - first));
                    return FacetTreeEmitter::LeafFlag | static_cast<UInt_32>(tree.blocks.size() - One<ASizeT>());
                }
                std::pair<ASizeT, ASizeT> ranges[Lanes];
                auto count = Zero<ASizeT>();
                childRanges(first, last, ASizeT{3}, costSplits, ranges, count);

                const auto nodeIndex = tree.nodes.size();
                tree.nodes.emplace_back();
                Float3 centers3[Lanes]{};
                Float3 halfSizes[Lanes]{};
                Float3 axes[Lanes]{};
                Float3 along[Lanes]{};
                Float3 against[Lanes]{};
                auto cosines = One<Float8>();
                auto sines = Zero<Float8>();
                auto areas = Zero<Float8>();
                UInt_32 links[Lanes];
                std::fill(std::begin(links), std::end(links), FacetTreeEmitter::NoChild);
                bounds = Bounds();
                for (auto child = Zero<ASizeT>(); child < count; ++child)
                {
                    Bounds childBounds;
                    links[child] =
                        build(ranges[child].first, ranges[child].second, costSplits + ASizeT{3}, childBounds);
                    const auto halfSize = Half<Float4>() * (childBounds.maximum - childBounds.minimum);
                    centers3[child] = convert<Float3>(Half<Float4>() * (childBounds.minimum + childBounds.maximum));
                    halfSizes[child] = convert<Float3>(halfSize);
                    axes[child] = convert<Float3>(childBounds.axis);
                    const auto whole = !(childBounds.angle < Pi<Float>());
                    cosines[child] = whole ? NegativeOne<Float>() : std::cos(childBounds.angle);
                    sines[child] = whole ? Zero<Float>() : std::sin(childBounds.angle);
                    areas[child] = childBounds.area;
                    along[child] = convert<Float3>(childBounds.along);
                    against[child] = convert<Float3>(childBounds.against);
                    merge(bounds, childBounds);
                }
                auto& node = tree.nodes[nodeIndex];
                node.centers = Float3x8(centers3);
                node.halfSizes = Float3x8(halfSizes);
                node.axes = Float3x8(axes);
                node.cosines = cosines;
                node.sines = sines;
                node.areas = areas;
                node.areasAlong = Float3x8(along);
                node.areasAgainst = Float3x8(against);
                std::copy(std::begin(links), std::end(links), std::begin(node.links));
                return static_cast<UInt_32>(nodeIndex);
            }
        };

        // The cosine of the difference of two angles within [0, pi] by their sines and cosines, 1 where the first isn't
        // the larger; and its sine, 0 there
        [[nodiscard]] Float8 cosineOfDifference(
            const Float8& sine, const Float8& cosine, const Float8& otherSine, const Float8& otherCosine
        ) noexcept
        {
            return select(cosine > otherCosine, One<Float8>(), cosine * otherCosine + sine * otherSine);
        }

        [[nodiscard]] Float8 sineOfDifference(
            const Float8& sine, const Float8& cosine, const Float8& otherSine, const Float8& otherCosine
        ) noexcept
        {
            return select(cosine > otherCosine, Zero<Float8>(), sine * otherCosine - cosine * otherSine);
        }

        [[nodiscard]] Float8 sineOf(const Float8& cosine) noexcept
        {
            return sqrt(max(One<Float8>() - cosine * cosine, Zero<Float8>()));
        }

        // The lane picked among the weights by a variable in [0, 1): its share of all, and the variable's place within
        // it, in [0, 1) again; no lane where no weight is above 0
        struct Pick
        {
            ASizeT lane;
            Float share;
            Float within;
        };

        [[nodiscard]] Pick pick(const Float8& weights, const Float xi) noexcept
        {
            const auto whole = horizontalSum(weights);
            if (!(whole > Zero<Float>()) || !(whole < Infinity<Float>()))
            {
                return {Lanes, Zero<Float>(), Zero<Float>()};
            }
            const auto place = xi * whole;
            auto lane = Lanes;
            auto start = Zero<Float>();
            auto end = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < Lanes; ++index)
            {
                const auto weight = weights[index];
                if (!(weight > Zero<Float>()))
                {
                    continue;
                }
                lane = index;
                start = end;
                end += weight;
                if (place < end)
                {
                    break;
                }
            }
            const auto weight = weights[lane];
            return {
                lane, weight / whole,
                clamp((place - start) / weight, Zero<Float>(), One<Float>() - Half<Float>() * Epsilon<Float>())
            };
        }

        // What a leaf's facets may bring to the point, per radiance: their area by the cosines at their middle (the
        // point's at least a share of the highest corner's) per the squared distance, which counts as at least a
        // share of their size; none for those that face away or lie below the point's horizon
        [[nodiscard]] Float8 facetWeights(const FacetEmitter::Block& block, const FacetTreeEmitter::View& view) noexcept
        {
            const auto normal = convert<Float3>(view.normal);
            const auto corners = block.corners - Float3x8(convert<Float3>(view.point));
            const auto heights = -dot(corners, block.normals);
            const auto first = dot(corners, normal);
            const auto second = first + dot(block.firstEdges, normal);
            const auto third = first + dot(block.secondEdges, normal);
            const auto highest = max(first, max(second, third));
            const auto lit = (heights > Zero<Float8>()) & (block.areas > Zero<Float8>()) & (highest > Zero<Float8>());
            const auto middle = (first + second + third) * Float8(One<Float>() / static_cast<Float>(3));
            const auto over = max(middle, highest * Float8(HorizonShare));
            const auto centers = multiplyAdd(
                block.firstEdges + block.secondEdges, Float8(One<Float>() / static_cast<Float>(3)), corners
            );
            const auto edgesSquared =
                max(dot(block.firstEdges, block.firstEdges), dot(block.secondEdges, block.secondEdges));
            const auto centersSquared = dot(centers, centers);
            // near facets light the point by far more or less than their middles tell: the block's exact light
            if (anyTrue(lit & (edgesSquared > Float8(sqr(NearReach)) * centersSquared)))
            {
                return FacetEmitter::lightOf(block, view.point, view.normal);
            }
            const auto distancesSquared =
                max(max(centersSquared, edgesSquared * Float8(NearestSquared)), Float8(Tiny));
            return select(
                lit, block.areas * heights * over / (distancesSquared * distancesSquared), Zero<Float8>()
            );
        }

        // Whether a facet (its first corner relative to the point) is near for its size
        [[nodiscard]] bool isNear(const FacetEmitter::Facet& facet) noexcept
        {
            const auto center =
                multiplyAdd(facet.firstEdge + facet.secondEdge, Float4(One<Float>() / static_cast<Float>(3)), facet.corner);
            const auto edgeSquared =
                max(dot3(facet.firstEdge, facet.firstEdge), dot3(facet.secondEdge, facet.secondEdge));
            return edgeSquared > sqr(NearReach) * dot3(center, center);
        }

        // The angle between two unit vectors, precise for small ones and for those near pi
        [[nodiscard]] Float angleBetween(const Float4& from, const Float4& to) noexcept
        {
            if (dot3(from, to) < Zero<Float>())
            {
                return Pi<Float>()
                    - Two<Float>() * std::asin(min(Half<Float>() * length3(from + to), One<Float>()));
            }
            return Two<Float>() * std::asin(min(Half<Float>() * length3(to - from), One<Float>()));
        }

        // The spherical triangle a facet is seen as: the unit directions to its corners and the angle at the first,
        // and its solid angle (0 for one that is none)
        struct SphericalTriangle
        {
            Float4 first;
            Float4 second;
            Float4 third;
            Float angle;
            Float solidAngle;
        };

        [[nodiscard]] SphericalTriangle sphericalTriangleOf(const FacetEmitter::Facet& facet) noexcept
        {
            SphericalTriangle triangle{};
            const auto second = facet.corner + facet.firstEdge;
            const auto third = facet.corner + facet.secondEdge;
            const auto lengths = Float4(
                dot3(facet.corner, facet.corner), dot3(second, second), dot3(third, third), One<Float>()
            );
            if (!allTrue(lengths > Float4(Tiny)))
            {
                return triangle;
            }
            triangle.first = facet.corner / Float4(std::sqrt(x(lengths)));
            triangle.second = second / Float4(std::sqrt(y(lengths)));
            triangle.third = third / Float4(std::sqrt(z(lengths)));
            // the planes of its sides
            const auto firstSide = cross3(triangle.first, triangle.second);
            const auto secondSide = cross3(triangle.second, triangle.third);
            const auto thirdSide = cross3(triangle.third, triangle.first);
            const auto sides =
                Float4(dot3(firstSide, firstSide), dot3(secondSide, secondSide), dot3(thirdSide, thirdSide), One<Float>());
            if (!allTrue(sides > Float4(Tiny)))
            {
                return triangle;
            }
            const auto firstPlane = firstSide / Float4(std::sqrt(x(sides)));
            const auto secondPlane = secondSide / Float4(std::sqrt(y(sides)));
            const auto thirdPlane = thirdSide / Float4(std::sqrt(z(sides)));
            triangle.angle = angleBetween(firstPlane, -thirdPlane);
            const auto secondAngle = angleBetween(secondPlane, -firstPlane);
            const auto thirdAngle = angleBetween(thirdPlane, -secondPlane);
            triangle.solidAngle = max(triangle.angle + secondAngle + thirdAngle - Pi<Float>(), Zero<Float>());
            return triangle;
        }

        // A unit vector's part across another, as a unit vector
        [[nodiscard]] Float4 across(const Float4& vector, const Float4& along) noexcept
        {
            const auto part = vector - along * Float4(dot3(vector, along));
            return part / Float4(max(length3(part), static_cast<Float>(1e-12)));
        }

        // A direction even in the triangle's solid angle for two variables in [0, 1) (Arvo 1995)
        [[nodiscard]] Float4 sampleSphericalTriangle(const SphericalTriangle& triangle, const Float xiX, const Float xiY) noexcept
        {
            // the part of the solid angle, as the angles' sum of the triangle that has it
            const auto partSum = Pi<Float>() + xiX * triangle.solidAngle;
            const auto cosAngle = std::cos(triangle.angle);
            const auto sinAngle = std::sin(triangle.angle);
            const auto sinPhi = std::sin(partSum) * cosAngle - std::cos(partSum) * sinAngle;
            const auto cosPhi = std::cos(partSum) * cosAngle + std::sin(partSum) * sinAngle;
            const auto k1 = cosPhi + cosAngle;
            const auto k2 = sinPhi - sinAngle * dot3(triangle.first, triangle.second);
            const auto denominator = (k2 * sinPhi + k1 * cosPhi) * sinAngle;
            const auto cosThird = vectorization::abs(denominator) > Tiny
                ? clamp(
                    (k2 + (k2 * cosPhi - k1 * sinPhi) * cosAngle) / denominator, NegativeOne<Float>(), One<Float>()
                )
                : One<Float>();
            const auto sinThird = std::sqrt(max(One<Float>() - sqr(cosThird), Zero<Float>()));
            // the part's third corner, on the arc from the first to the third
            const auto corner =
                triangle.first * Float4(cosThird) + across(triangle.third, triangle.first) * Float4(sinThird);
            // along the arc from the second corner to it
            const auto cosine = One<Float>() - xiY * (One<Float>() - dot3(corner, triangle.second));
            const auto sine = std::sqrt(max(One<Float>() - sqr(cosine), Zero<Float>()));
            return triangle.second * Float4(cosine) + across(corner, triangle.second) * Float4(sine);
        }

        // A block's facet in a lane, its first corner relative to the point
        [[nodiscard]] FacetEmitter::Facet
        facetOf(const FacetEmitter::Block& block, const ASizeT lane, const Float4& point) noexcept
        {
            return {
                convert<Float4>(aos(block.corners, lane)) - zeroW(point), convert<Float4>(aos(block.firstEdges, lane)),
                convert<Float4>(aos(block.secondEdges, lane)), convert<Float4>(aos(block.normals, lane)),
                block.areas[lane]
            };
        }
    }

    std::optional<FacetTreeEmitter> FacetTreeEmitter::of(const Form& form, const MFloat4x4& model)
    {
        const auto facets = FacetEmitter::of(form, model, MostFacets);
        if (!facets)
        {
            return std::nullopt;
        }
        return of(*facets);
    }

    FacetTreeEmitter FacetTreeEmitter::of(const FacetEmitter& facets)
    {
        FacetTreeEmitter tree;
        tree.depth = facets.depth;
        tree.areaScale = facets.areaScale;
        tree.blocks.reserve(facets.facets.size() / (Lanes / 2) + One<ASizeT>());
        Builder builder(facets.facets, tree);
        Bounds bounds;
        if (const auto root = builder.build(Zero<ASizeT>(), facets.facets.size(), Zero<ASizeT>(), bounds);
            (root & LeafFlag) != Zero<UInt_32>())
        {
            // a single leaf under a root of its own
            auto& node = tree.nodes.emplace_back();
            const auto halfSize = Half<Float4>() * (bounds.maximum - bounds.minimum);
            const auto none = Zero<Float8>();
            node.centers = Float3x8(convert<Float3>(Half<Float4>() * (bounds.minimum + bounds.maximum)));
            node.halfSizes = Float3x8(convert<Float3>(halfSize));
            const auto whole = !(bounds.angle < Pi<Float>());
            node.axes = Float3x8(convert<Float3>(bounds.axis));
            node.cosines = Float8(whole ? NegativeOne<Float>() : std::cos(bounds.angle));
            node.sines = Float8(whole ? Zero<Float>() : std::sin(bounds.angle));
            node.areas = none;
            node.areas[Zero<ASizeT>()] = bounds.area;
            node.areasAlong = Float3x8(convert<Float3>(bounds.along));
            node.areasAgainst = Float3x8(convert<Float3>(bounds.against));
            std::fill(std::begin(node.links), std::end(node.links), NoChild);
            node.links[Zero<ASizeT>()] = root;
        }
        return tree;
    }

    Float FacetTreeEmitter::area() const noexcept
    {
        auto areas = Zero<Float8>();
        for (const auto& block : blocks)
        {
            areas += block.areas;
        }
        return areaScale * horizontalSum(areas);
    }

    ASizeT FacetTreeEmitter::facetPlaces() const noexcept
    {
        return blocks.size() * Lanes;
    }

    FacetEmitter::Facet FacetTreeEmitter::facetAt(const ASizeT place) const noexcept
    {
        return facetOf(blocks[place / Lanes], place % Lanes, Zero<Float4>());
    }

    void FacetTreeEmitter::weigh(const std::span<const Float> perPlace)
    {
        placeWeights.clear();
        if (!perPlace.empty())
        {
            placeWeights.assign(blocks.size(), One<Float8>());
            for (auto place = Zero<ASizeT>(); place < min(perPlace.size(), blocks.size() * Lanes); ++place)
            {
                placeWeights[place / Lanes][place % Lanes] = perPlace[place];
            }
        }
        // the areas of what each link leads to, weighted, as the nodes keep them of their children (Bounds)
        struct Sums
        {
            Float area{Zero<Float>()};
            Float4 along{Zero<Float4>()};
            Float4 against{Zero<Float4>()};
        };
        const auto sumsOf = [this](const auto& self, const UInt_32 link) -> Sums
        {
            Sums sums;
            if ((link & LeafFlag) != Zero<UInt_32>())
            {
                const auto index = static_cast<ASizeT>(link & ~LeafFlag);
                const auto& block = blocks[index];
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    const auto area = placeWeights.empty() ? block.areas[lane] : block.areas[lane] * placeWeights[index][lane];
                    const auto seen = convert<Float4>(aos(block.normals, lane)) * Float4(area);
                    sums.area += area;
                    sums.along += max(seen, Zero<Float4>());
                    sums.against += max(-seen, Zero<Float4>());
                }
                return sums;
            }
            Float3 along[Lanes]{};
            Float3 against[Lanes]{};
            auto areas = Zero<Float8>();
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                // (by index: the nodes' list doesn't change, but a reference would outlive nothing either way)
                if (const auto child = nodes[link].links[lane]; child != NoChild)
                {
                    const auto childSums = self(self, child);
                    areas[lane] = childSums.area;
                    along[lane] = convert<Float3>(childSums.along);
                    against[lane] = convert<Float3>(childSums.against);
                    sums.area += childSums.area;
                    sums.along += childSums.along;
                    sums.against += childSums.against;
                }
            }
            auto& node = nodes[link];
            node.areas = areas;
            node.areasAlong = Float3x8(along);
            node.areasAgainst = Float3x8(against);
            return sums;
        };
        if (!nodes.empty())
        {
            sumsOf(sumsOf, Zero<UInt_32>());
        }
    }

    Float8 FacetTreeEmitter::importance(const Node& node, const View& view) const noexcept
    {
        // from the point to the children's centers, component-wise
        const auto toCenters = node.centers - Float3x8(convert<Float3>(view.point));
        const auto distancesSquared = dot(toCenters, toCenters);
        const auto towards = toCenters / sqrt(max(distancesSquared, Float8(Tiny)));
        const auto alongX = soa<VectorIndices::X>(towards);
        const auto alongY = soa<VectorIndices::Y>(towards);
        const auto alongZ = soa<VectorIndices::Z>(towards);
        // The cone of the directions to a child's facets around the direction to its center: that of the sphere around
        // their box; all directions from inside it. (The box's own cone, the least cosine of its 8 corners'
        // directions, is narrower for flat and long boxes, but took a third of a descent's time for nothing: what a
        // child counts by is below, and these cones only tell which children can't light the point at all.)
        const auto radiiSquared = dot(node.halfSizes, node.halfSizes);
        const auto sinesSquared = min(radiiSquared / max(distancesSquared, Float8(Tiny)), One<Float8>());
        const auto inside = distancesSquared <= radiiSquared;
        const auto boxCosines = select(inside, NegativeOne<Float8>(), sqrt(One<Float8>() - sinesSquared));
        const auto boxSines = select(inside, Zero<Float8>(), sqrt(sinesSquared));
        // the least angle between a facet's normal and the direction from it to the point: the angle to the cone's
        // axis less the cone's and the box's
        const auto axisCosines = -dot(node.axes, towards);
        const auto axisSines = sineOf(axisCosines);
        const auto offCone = cosineOfDifference(axisSines, axisCosines, node.sines, node.cosines);
        const auto offConeSines = sineOfDifference(axisSines, axisCosines, node.sines, node.cosines);
        const auto facing = cosineOfDifference(offConeSines, offCone, boxSines, boxCosines);
        // the least angle between the point's normal and the direction to a facet
        const auto normalCosines = dot(towards, convert<Float3>(view.normal));
        const auto over = cosineOfDifference(sineOf(normalCosines), normalCosines, boxSines, boxCosines);
        const auto reached = max(distancesSquared, max(radiiSquared, Float8(Tiny)));
        // Those cosines are the best a child's facets may have: a child that holds facets on all sides of a form, or
        // lies across the point's horizon, would get its whole area's share of the samples, and of a cylinder's mesh
        // seen from below, two of three samples went to children none of whose facets lit the point. So a child
        // counts by what its facets show its center's direction, their areas as seen along the axes (never less than
        // they show it), and by the cosine of its center over the horizon; of the bounds a share is kept, so that no
        // child that may light the point goes without samples.
        const auto none = Zero<Float8>();
        const auto shown = max(-alongX, none) * soa<VectorIndices::X>(node.areasAlong)
            + max(alongX, none) * soa<VectorIndices::X>(node.areasAgainst)
            + max(-alongY, none) * soa<VectorIndices::Y>(node.areasAlong)
            + max(alongY, none) * soa<VectorIndices::Y>(node.areasAgainst)
            + max(-alongZ, none) * soa<VectorIndices::Z>(node.areasAlong)
            + max(alongZ, none) * soa<VectorIndices::Z>(node.areasAgainst);
        const auto seen = max(shown, node.areas * facing * Float8(BoundShare));
        const auto above = max(normalCosines, over * Float8(BoundShare));
        return select(
            (facing > Zero<Float8>()) & (over > Zero<Float8>()) & (node.areas > Zero<Float8>()),
            seen * above / reached, Zero<Float8>()
        );
    }

    FacetTreeEmitter::View FacetTreeEmitter::viewFrom(const Float4& point, const Float4& normal) const noexcept
    {
        View view;
        view.point = zeroW(point);
        view.normal = normal;
        std::fill(std::begin(view.weighedLinks), std::end(view.weighedLinks), NoChild);
        std::fill(std::begin(view.cutLinks), std::end(view.cutLinks), NoChild);
        // how near the entries' boxes are for their size: their radii per their distances, squared
        Float8 nearness[View::CutBlocks];
        const auto take = [&](const ASizeT block, const Node& node)
        {
            view.cutWeights[block] = importance(node, view);
            std::copy(std::begin(node.links), std::end(node.links), view.cutLinks + block * Lanes);
            const auto toCenters = node.centers - Float3x8(convert<Float3>(view.point));
            nearness[block] = dot(node.halfSizes, node.halfSizes) / max(dot(toCenters, toCenters), Float8(Tiny));
        };
        take(Zero<ASizeT>(), nodes.front());
        view.cutBlocks = One<ASizeT>();
        while (view.cutBlocks < View::CutBlocks)
        {
            // the near node that may bring the most
            auto split = View::CutBlocks * Lanes;
            auto most = Zero<Float>();
            for (auto block = Zero<ASizeT>(); block < view.cutBlocks; ++block)
            {
                for (auto nearBits = static_cast<UInt_32>(isNegative(
                         (nearness[block] > Float8(SplitNearness)) & (view.cutWeights[block] > Zero<Float8>())
                     ));
                     nearBits != Zero<UInt_32>(); nearBits &= nearBits - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(nearBits));
                    if ((view.cutLinks[block * Lanes + lane] & LeafFlag) == Zero<UInt_32>()
                        && view.cutWeights[block][lane] > most)
                    {
                        most = view.cutWeights[block][lane];
                        split = block * Lanes + lane;
                    }
                }
            }
            if (split == View::CutBlocks * Lanes)
            {
                break;
            }
            take(view.cutBlocks++, nodes[view.cutLinks[split]]);
            view.cutWeights[split / Lanes][split % Lanes] = Zero<Float>();
            view.cutLinks[split] = NoChild;
        }
        view.cutWhole = Zero<Float>();
        for (auto block = Zero<ASizeT>(); block < view.cutBlocks; ++block)
        {
            view.cutSums[block] = horizontalSum(view.cutWeights[block]);
            view.cutWhole += view.cutSums[block];
        }
        return view;
    }

    const Float8& FacetTreeEmitter::weightsOf(const UInt_32 link, const View& view) const noexcept
    {
        // a leaf's flag is its link's highest bit: leaves and nodes of the same index take different slots
        const auto slot = static_cast<ASizeT>((link ^ (link >> 28u)) & (View::WeighedLinks - One<UInt_32>()));
        if (view.weighedLinks[slot] != link)
        {
            view.weighedLinks[slot] = link;
            view.weights[slot] = (link & LeafFlag) != Zero<UInt_32>() ? facetWeights(blocks[link & ~LeafFlag], view)
                                                                    : importance(nodes[link], view);
            if ((link & LeafFlag) != Zero<UInt_32>() && !placeWeights.empty())
            {
                view.weights[slot] = view.weights[slot] * placeWeights[link & ~LeafFlag];
            }
        }
        return view.weights[slot];
    }

    Float FacetTreeEmitter::irradianceEstimate(const View& view) const noexcept
    {
        return min(areaScale * view.cutWhole, Pi<Float>());
    }

    FacetTreeEmitter::Samples FacetTreeEmitter::sample(
        const View& view, const Float8& xiPick, const Float8& xiX, const Float8& xiY, const ASizeT count
    ) const noexcept
    {
        Float3 corners[Lanes]{};
        Float3 firstEdges[Lanes]{};
        Float3 secondEdges[Lanes]{};
        Float3 normals[Lanes]{};
        // a near facet's point, where it has one
        Float3 nearPoints[Lanes]{};
        // the facets' areas per the share of the picks they get, and a near one's solid angle per that share
        auto areasPerShare = Zero<Float8>();
        auto nearSolidAngles = Zero<Float8>();
        // 1 in the lanes of near facets
        auto nearFlags = Zero<Float8>();
        auto anyNear = false;
        for (auto lane = Zero<ASizeT>(); lane < min(count, Lanes); ++lane)
        {
            // the cut's entry first: its block by the blocks' sums, then its lane
            if (!(view.cutWhole > Zero<Float>()) || !(view.cutWhole < Infinity<Float>()))
            {
                continue;
            }
            auto place = xiPick[lane] * view.cutWhole;
            auto block = Zero<ASizeT>();
            while (block + One<ASizeT>() < view.cutBlocks && !(place < view.cutSums[block]))
            {
                place -= view.cutSums[block++];
            }
            auto picked = pick(
                view.cutWeights[block],
                clamp(place / view.cutSums[block], Zero<Float>(), One<Float>() - Half<Float>() * Epsilon<Float>())
            );
            if (picked.lane == Lanes)
            {
                continue;
            }
            auto share = picked.share * view.cutSums[block] / view.cutWhole;
            auto xi = picked.within;
            auto link = view.cutLinks[block * Lanes + picked.lane];
            auto weights = weightsOf(link, view);
            while (true)
            {
                picked = pick(weights, xi);
                if (picked.lane == Lanes)
                {
                    break;
                }
                share *= picked.share;
                xi = picked.within;
                if ((link & LeafFlag) != Zero<UInt_32>())
                {
                    break;
                }
                link = nodes[link].links[picked.lane];
                weights = weightsOf(link, view);
            }
            if (picked.lane == Lanes || !(share > Zero<Float>()))
            {
                continue;
            }
            const auto facet = facetOf(blocks[link & ~LeafFlag], picked.lane, view.point);
            corners[lane] = convert<Float3>(facet.corner);
            firstEdges[lane] = convert<Float3>(facet.firstEdge);
            secondEdges[lane] = convert<Float3>(facet.secondEdge);
            normals[lane] = convert<Float3>(facet.normal);
            areasPerShare[lane] = facet.area / share;
            if (isNear(facet))
            {
                // even in its solid angle, the point where that direction meets its plane
                nearFlags[lane] = One<Float>();
                anyNear = true;
                const auto triangle = sphericalTriangleOf(facet);
                if (!(triangle.solidAngle > Zero<Float>()))
                {
                    continue;
                }
                const auto direction = sampleSphericalTriangle(triangle, xiX[lane], xiY[lane]);
                const auto facing = dot3(direction, facet.normal);
                if (!(facing < Zero<Float>()))
                {
                    continue;
                }
                // In single precision a sliver's direction may leave it (of a cylinder's 400 side facets, 0.6 by 0.01
                // seen from 1 away, one in a hundred): the point's shares of the edges, kept inside the facet
                const auto fromCorner =
                    direction * Float4(dot3(facet.corner, facet.normal) / facing) - facet.corner;
                const auto perDoubleArea = Half<Float>() / facet.area;
                const auto along = max(dot3(cross3(fromCorner, facet.secondEdge), facet.normal) * perDoubleArea, Zero<Float>());
                const auto across = max(dot3(cross3(facet.firstEdge, fromCorner), facet.normal) * perDoubleArea, Zero<Float>());
                const auto fit = One<Float>() / max(along + across, One<Float>());
                nearPoints[lane] = convert<Float3>(
                    facet.corner + facet.firstEdge * Float4(along * fit) + facet.secondEdge * Float4(across * fit)
                );
                nearSolidAngles[lane] = triangle.solidAngle / share;
            }
        }
        // equal areas of a triangle by the square root of one variable
        const auto roots = sqrt(xiX);
        const auto alongSecond = roots * xiY;
        const auto farPoints = multiplyAdd(
            Float3x8(secondEdges), alongSecond,
            multiplyAdd(Float3x8(firstEdges), roots - alongSecond, Float3x8(corners))
        );
        const auto distancesSquared = dot(farPoints, farPoints);
        const auto facing = max(-dot(farPoints, Float3x8(normals)), Zero<Float8>());
        const auto farSolidAngles =
            areasPerShare * facing / max(distancesSquared * sqrt(distancesSquared), Float8(Tiny * Tiny));
        if (!anyNear)
        {
            return {farPoints, farSolidAngles * Float8(areaScale)};
        }
        const auto near = nearFlags > Zero<Float8>();
        return {
            select(near, Float3x8(nearPoints), farPoints),
            select(near, nearSolidAngles, farSolidAngles) * Float8(areaScale)
        };
    }

    Float FacetTreeEmitter::density(const View& view, const Float4& toPoint, const Float tolerance) const noexcept
    {
        const auto reach = max(tolerance, depth);
        const auto point3 = Float3x8(convert<Float3>(view.point));
        const auto direction = Float3x8(convert<Float3>(toPoint));
        const auto end = Float3x8(convert<Float3>(view.point + zeroW(toPoint)));

        // the facet the direction meets, among the leaves whose boxes hold the point: the one in whose plane the
        // point lies best, and the way down to it
        struct Way
        {
            UInt_32 nodes[MaxDepth];
            ASizeT lanes[MaxDepth];
            ASizeT length;
        };
        auto way = Way{};
        auto found = Way{};
        auto foundBlock = blocks.size();
        auto foundLane = Zero<ASizeT>();
        auto nearest = reach;
        auto share = One<Float>();

        const auto searchLeaf = [&](const ASizeT blockIndex)
        {
            const auto& [corners, firstEdges, secondEdges, normals, areas] = blocks[blockIndex];
            const auto toCorners = corners - point3;
            const auto facing = -dot(direction, normals);
            // how far the point is off the facets' planes, and the shares of their edges where the direction meets them
            const auto heights = -dot(toCorners, normals);
            const auto offsets = abs(heights - facing);
            const auto shares = heights / max(facing, Float8(Tiny));
            const auto fromCorner = direction * shares - toCorners;
            const auto perDoubleArea = Half<Float8>() / max(areas, Float8(Tiny * Tiny));
            const auto first = dot(cross(fromCorner, secondEdges), normals) * perDoubleArea;
            const auto second = dot(cross(firstEdges, fromCorner), normals) * perDoubleArea;
            constexpr auto Margin = static_cast<Float>(1e-4);
            const auto inside = (first >= Float8(-Margin)) & (second >= Float8(-Margin))
                & (first + second <= Float8(One<Float>() + Margin));
            const auto holds = inside & (facing > Zero<Float8>()) & (areas > Zero<Float8>());
            // beside an edge, within the margin, the facet that holds the point counts before its neighbour: by how far
            // the point is outside, as a length (thin facets' margins are a large share of them)
            const auto outside = max(-min(min(first, second), One<Float8>() - first - second), Zero<Float8>());
            const auto heldOffsets = select(holds, offsets + outside * sqrt(areas), Infinity<Float8>());
            if (const auto offset = min(heldOffsets); offset < nearest)
            {
                nearest = offset;
                foundBlock = blockIndex;
                foundLane = argmin(heldOffsets);
                share = shares[foundLane];
                found = way;
            }
        };
        const auto search = [&](const auto& self, const UInt_32 nodeIndex) -> void
        {
            if (way.length == MaxDepth)
            {
                return;
            }
            const auto& node = nodes[nodeIndex];
            const auto fromCenters = end - node.centers;
            const auto reaches = node.halfSizes + Float3x8(Float3(reach));
            const auto level = way.length++;
            way.nodes[level] = nodeIndex;
            for (auto holding = static_cast<UInt_32>(isNegative(
                     (abs(soa<VectorIndices::X>(fromCenters)) <= soa<VectorIndices::X>(reaches))
                     & (abs(soa<VectorIndices::Y>(fromCenters)) <= soa<VectorIndices::Y>(reaches))
                     & (abs(soa<VectorIndices::Z>(fromCenters)) <= soa<VectorIndices::Z>(reaches))
                     & (node.areas > Zero<Float8>())
                 ));
                 holding != Zero<UInt_32>(); holding &= holding - One<UInt_32>())
            {
                const auto lane = static_cast<ASizeT>(std::countr_zero(holding));
                way.lanes[level] = lane;
                if (const auto link = node.links[lane]; (link & LeafFlag) != Zero<UInt_32>())
                {
                    searchLeaf(link & ~LeafFlag);
                }
                else
                {
                    self(self, link);
                }
            }
            --way.length;
        };
        search(search, Zero<UInt_32>());
        if (foundBlock == blocks.size())
        {
            return Zero<Float>();
        }

        // the share of the picks that the facet gets: that of the cut's entry on its way, then down from there
        auto picks = Zero<Float>();
        auto below = found.length;
        for (auto level = Zero<ASizeT>(); level < found.length && below == found.length; ++level)
        {
            const auto link = nodes[found.nodes[level]].links[found.lanes[level]];
            for (auto entry = Zero<ASizeT>(); entry < view.cutBlocks * Lanes; ++entry)
            {
                if (view.cutLinks[entry] == link)
                {
                    picks = view.cutWeights[entry / Lanes][entry % Lanes] / view.cutWhole;
                    below = level + One<ASizeT>();
                    break;
                }
            }
        }
        if (!(picks > Zero<Float>()))
        {
            return Zero<Float>();
        }
        for (auto level = below; level < found.length; ++level)
        {
            const auto weights = importance(nodes[found.nodes[level]], view);
            const auto whole = horizontalSum(weights);
            if (!(whole > Zero<Float>()))
            {
                return Zero<Float>();
            }
            picks *= weights[found.lanes[level]] / whole;
        }
        const auto weights = placeWeights.empty() ? facetWeights(blocks[foundBlock], view)
                                                  : facetWeights(blocks[foundBlock], view) * placeWeights[foundBlock];
        const auto whole = horizontalSum(weights);
        if (!(whole > Zero<Float>()) || !(picks > Zero<Float>()))
        {
            return Zero<Float>();
        }
        picks *= weights[foundLane] / whole;

        const auto facet = facetOf(blocks[foundBlock], foundLane, view.point);
        if (isNear(facet))
        {
            const auto solidAngle = sphericalTriangleOf(facet).solidAngle;
            return solidAngle > Zero<Float>() ? picks / (solidAngle * areaScale) : Zero<Float>();
        }
        const auto onFacet = toPoint * Float4(share);
        const auto distanceSquared = dot3(onFacet, onFacet);
        const auto cosine = -dot3(facet.normal, onFacet);
        if (!(cosine > Zero<Float>()))
        {
            return Zero<Float>();
        }
        return picks * distanceSquared * std::sqrt(distanceSquared) / (facet.area * cosine * areaScale);
    }
}
