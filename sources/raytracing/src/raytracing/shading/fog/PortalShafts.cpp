#include "raytracing/shading/fog/PortalShafts.h"
#include "../../../stdafx.h"

#include <bit>

namespace raytracer
{
    namespace
    {
        // How much wider than its portal a shaft is, per the portal's size: a portal need not fill its opening exactly
        constexpr auto Margin = static_cast<Float>(0.02);

        // A light that comes in at less than this cosine to a portal's plane makes no shaft
        constexpr auto GrazingCosine = static_cast<Float>(1e-4);
    }

    PortalShafts::PortalShafts(
        const EnvironmentPortals& portals, const Float4& toLight, const Float spread, const Ray& ray, const Float from,
        const Float to
    ) noexcept
        : froms(Uninitialized{}), tos(Uninitialized{})
    {
        const auto origin = Float3x8(convert<Float3>(ray.origin));
        const auto direction = Float3x8(convert<Float3>(ray.direction));
        const auto towards = Float3x8(convert<Float3>(toLight));
        // 8 portals at a time
        for (auto first = Zero<ASizeT>(); first < portals.size(); first += Float8::SIZE)
        {
            const auto normal =
                Float3x8(portals.normalX.block(first), portals.normalY.block(first), portals.normalZ.block(first));
            const auto axisU =
                Float3x8(portals.axisUX.block(first), portals.axisUY.block(first), portals.axisUZ.block(first));
            const auto axisV =
                Float3x8(portals.axisVX.block(first), portals.axisVY.block(first), portals.axisVZ.block(first));
            const auto local = origin
                - Float3x8(portals.centerX.block(first), portals.centerY.block(first), portals.centerZ.block(first));
            const auto depth = dot(local, normal);
            const auto depthSlope = dot(direction, normal);
            // the parts where a bound that is linear along the ray, value + slope t, isn't negative
            const auto clip = [](const Float8& value, const Float8& slope, Float8& start, Float8& end)
            {
                const auto crossing = -value / slope;
                start = select(slope > Zero<Float8>(), max(start, crossing), start);
                end = select(slope < Zero<Float8>(), min(end, crossing), end);
                end = select((slope == Zero<Float8>()) & (value < Zero<Float8>()), start, end);
            };

            // the shaft: from a point in front of the portal, the way to the light meets its plane after depth per
            // `entering`, there within its half sizes, both linear along the ray
            const auto entering = -dot(towards, normal);
            const auto enters = entering > Float8(GrazingCosine);
            const auto perEntering = One<Float8>() / select(enters, entering, One<Float8>());
            auto start = Float8(from);
            auto end = Float8(to);
            clip(depth, depthSlope, start, end);
            const auto across = [&](const Float3x8& axis, const Float8& halfSize)
            {
                const auto shift = dot(towards, axis) * perEntering;
                const auto value = multiplyAdd(depth, shift, dot(local, axis));
                const auto slope = multiplyAdd(depthSlope, shift, dot(direction, axis));
                const auto wide = Float8(spread) * perEntering;
                const auto reach = multiplyAdd(depth, wide, halfSize * Float8(One<Float>() + Margin));
                const auto widens = depthSlope * wide;
                clip(reach - value, widens - slope, start, end);
                clip(reach + value, widens + slope, start, end);
            };
            across(axisU, portals.halfWidths.block(first));
            across(axisV, portals.halfHeights.block(first));

            // behind the portal
            auto outsideStart = Float8(from);
            auto outsideEnd = Float8(to);
            clip(-depth, -depthSlope, outsideStart, outsideEnd);

            const auto held = portals.halfWidths.block(first) > Zero<Float8>();
            const auto add = [this](const Float8::VectorBoolType& parts, const Float8& begins, const Float8& ends)
            {
                // (a list of those there are: the lanes as bits)
                for (auto lanes = static_cast<UInt_32>(isNegative(parts & (ends > begins))); lanes != Zero<UInt_32>();
                     lanes &= lanes - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                    froms[count] = begins[lane];
                    tos[count] = ends[lane];
                    ++count;
                }
            };
            add(held & enters, start, end);
            add(held, outsideStart, outsideEnd);
        }
    }

    Float8::VectorBoolType PortalShafts::contain(const Float8& distances) const noexcept
    {
        auto contained = distances < distances;
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            contained = contained | ((distances >= Float8(froms[index])) & (distances <= Float8(tos[index])));
        }
        return contained;
    }
}
