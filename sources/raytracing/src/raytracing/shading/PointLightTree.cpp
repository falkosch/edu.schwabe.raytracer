#include "raytracing/shading/PointLightTree.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

#include <algorithm>
#include <cassert>

namespace raytracer
{
    namespace
    {
        constexpr auto Tiny = static_cast<Float>(1e-12);
        constexpr auto Lanes = PointLightTree::Width;
    }

    PointLightTree::Node::Node() noexcept
        : centers(Float3x8(Zero<Float3>())), radiiSquared(Zero<Float8>()), powers(Zero<Float8>()), links()
    {
    }

    PointLightTree::Descent::Descent(const Float4& pointIn, const Float4& normalIn) noexcept
        : point(Float3x8(convert<Float3>(pointIn))), normal(convert<Float3>(normalIn))
    {
        std::ranges::fill(nodes, LeafFlag);
    }

    PointLightTree::PointLightTree() noexcept : lightCount(), allLights()
    {
    }

    PointLightTree::PointLightTree(
        const std::vector<std::unique_ptr<LightInfo>>& lights, const PointLightLanes& lanes,
        const SpectrumList& lightEmittance, const ASizeT minLights
    )
        : lightCount(), allLights(lights.size())
    {
        std::vector<UInt_32> held;
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto first = index - index % PointLightLanes::BlockSize;
            const auto spot = (lanes.spotLanes(first) >> (index - first)) & One<UInt_32>();
            (lanes.isPlain(index) && spot == Zero<UInt_32>() ? held : otherLights)
                .push_back(static_cast<UInt_32>(index));
        }
        if (held.size() < std::max(minLights, One<ASizeT>()))
        {
            otherLights.clear();
            return;
        }
        lightCount = held.size();

        struct Bounds
        {
            Float4 low;
            Float4 high;
            Float power;
        };
        const auto boundsOf = [&](const ASizeT begin, const ASizeT end)
        {
            auto bounds = Bounds{Float4(Infinity<Float>()), Float4(-Infinity<Float>()), Zero<Float>()};
            for (auto place = begin; place < end; ++place)
            {
                const auto position = zeroW(lights[held[place]]->position);
                bounds.low = min(bounds.low, position);
                bounds.high = max(bounds.high, position);
                bounds.power += horizontalSum(lightEmittance[held[place]].data);
            }
            return bounds;
        };
        // the lights of a range in two halves along the longest side of their box
        const auto halve = [&](const ASizeT begin, const ASizeT end)
        {
            const auto bounds = boundsOf(begin, end);
            const auto size = bounds.high - bounds.low;
            const auto axis = x(size) >= y(size) && x(size) >= z(size) ? Zero<ASizeT>()
                              : y(size) >= z(size)                    ? One<ASizeT>()
                                                                      : Two<ASizeT>();
            const auto middle = begin + (end - begin + One<ASizeT>()) / Two<ASizeT>();
            std::nth_element(
                held.begin() + static_cast<std::ptrdiff_t>(begin), held.begin() + static_cast<std::ptrdiff_t>(middle),
                held.begin() + static_cast<std::ptrdiff_t>(end),
                [&](const UInt_32 first, const UInt_32 second)
                {
                    return lights[first]->position[axis] < lights[second]->position[axis];
                }
            );
            return middle;
        };
        const auto build = [&](const auto& self, const ASizeT begin, const ASizeT end) -> UInt_32
        {
            const auto nodeIndex = static_cast<UInt_32>(nodes.size());
            nodes.emplace_back();
            // the children's ranges: the lights one by one, or three times halved
            ASizeT starts[Lanes + 1];
            if (end - begin <= Lanes)
            {
                for (auto lane = Zero<ASizeT>(); lane <= Lanes; ++lane)
                {
                    starts[lane] = std::min(begin + lane, end);
                }
            }
            else
            {
                starts[0] = begin;
                starts[Lanes] = end;
                for (auto step = Lanes; step > One<ASizeT>(); step /= Two<ASizeT>())
                {
                    for (auto lane = Zero<ASizeT>(); lane < Lanes; lane += step)
                    {
                        starts[lane + step / Two<ASizeT>()] = halve(starts[lane], starts[lane + step]);
                    }
                }
            }
            Float3 centers[Lanes];
            auto node = Node();
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                const auto first = starts[lane];
                const auto last = starts[lane + One<ASizeT>()];
                if (first == last)
                {
                    continue;
                }
                const auto bounds = boundsOf(first, last);
                const auto halfSize = Half<Float4>() * (bounds.high - bounds.low);
                centers[lane] = convert<Float3>(Half<Float4>() * (bounds.high + bounds.low));
                node.radiiSquared[lane] = dot3(halfSize, halfSize);
                node.powers[lane] = bounds.power;
                node.links[lane] = last - first == One<ASizeT>() ? LeafFlag | held[first] : self(self, first, last);
            }
            node.centers = Float3x8(centers);
            nodes[nodeIndex] = node;
            return nodeIndex;
        };
        build(build, Zero<ASizeT>(), held.size());
    }

    bool PointLightTree::empty() const noexcept
    {
        return nodes.empty();
    }

    ASizeT PointLightTree::size() const noexcept
    {
        return lightCount;
    }

    const std::vector<UInt_32>& PointLightTree::others() const noexcept
    {
        return otherLights;
    }

    PointLightTree::Pick PointLightTree::pick(const Float4& point, const Float4& normal, const Float xi) const noexcept
    {
        auto descent = Descent(point, normal);
        return pick(descent, xi);
    }

    PointLightTree::Pick PointLightTree::pick(Descent& descent, Float xi) const noexcept
    {
        const auto none = Pick{allLights, Zero<Float>()};
        if (nodes.empty())
        {
            return none;
        }
        const auto weigh = [&descent](const Node& node)
        {
            const auto toCenters = node.centers - descent.point;
            const auto distancesSquared = dot(toCenters, toCenters);
            // the best cosine of a light of the child to the normal: that to its center's direction turned by the
            // angle its sphere is seen under, 1 from inside it; a light's own (radius 0)
            const auto cosines = dot(toCenters, descent.normal) / sqrt(max(distancesSquared, Float8(Tiny)));
            const auto sinesSquared = min(node.radiiSquared / max(distancesSquared, Float8(Tiny)), One<Float8>());
            const auto sphereCosines = sqrt(One<Float8>() - sinesSquared);
            const auto turned = cosines * sphereCosines
                + sqrt(max(One<Float8>() - cosines * cosines, Zero<Float8>()) * sinesSquared);
            const auto best = select(cosines >= sphereCosines, One<Float8>(), max(turned, Zero<Float8>()));
            return select(
                node.powers > Zero<Float8>(),
                node.powers * best / max(max(distancesSquared, node.radiiSquared), Float8(Tiny)), Zero<Float8>()
            );
        };
        auto share = One<Float>();
        auto link = Zero<UInt_32>();
        for (auto level = Zero<ASizeT>();; ++level)
        {
            const auto& node = nodes[link];
            // (a deeper tree's lower levels share the last place)
            const auto kept = std::min(level, Descent::KeptLevels - One<ASizeT>());
            if (descent.nodes[kept] != link)
            {
                descent.nodes[kept] = link;
                descent.weights[kept] = weigh(node);
                descent.sums[kept] = horizontalSum(descent.weights[kept]);
            }
            const auto& weights = descent.weights[kept];
            const auto whole = descent.sums[kept];
            if (!(whole > Zero<Float>()) || !(whole < Infinity<Float>()))
            {
                return none;
            }
            // the lane the variable falls into along the weights' running sum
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
            share *= weight / whole;
            xi = clamp((place - start) / weight, Zero<Float>(), One<Float>() - Half<Float>() * Epsilon<Float>());
            link = node.links[lane];
            if ((link & LeafFlag) != Zero<UInt_32>())
            {
                return {static_cast<ASizeT>(link & ~LeafFlag), share};
            }
        }
    }
}
