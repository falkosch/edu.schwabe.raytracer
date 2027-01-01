#include "raytracing/shading/heat/HeatPlumes.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The gravity (m / s^2), the air's heat capacity (J / (kg K)) and its density times its temperature at sea
        // level (kg K / m^3: 1.2 kg / m^3 at 20 degrees Celsius)
        constexpr auto Gravity = static_cast<Float>(9.81);
        constexpr auto HeatCapacity = static_cast<Float>(1005);
        constexpr auto DensityKelvins = static_cast<Float>(352.8);

        // Heskestad's factors of the excess and the speed on the axis, the half width per height and the virtual
        // origin's term of the power. A fire's origin lies 1.02 diameters below it, as its plume is narrower than it
        // is; what is only warm starts as wide as it is: the origin lies where twice the half width is its radius
        constexpr auto ExcessFactor = static_cast<Float>(9.1);
        constexpr auto SpeedFactor = static_cast<Float>(3.4);
        constexpr auto WidthPerHeight = static_cast<Float>(0.12);
        constexpr auto OriginPerDiameter = static_cast<Float>(-1.0 / (4.0 * 0.12));
        constexpr auto OriginPerPower = static_cast<Float>(0.083);
        constexpr auto OriginExponent = static_cast<Float>(0.4);
        constexpr auto Kilowatt = static_cast<Float>(1000);

        // The least height above the origin (m), where the fits end, and the distance from the axis per height within
        // which a plume of the air's own temperature has anything: there the profile is below 1e-4 (2^(-(0.5 / 0.12)^2)
        // = 6e-6). A warmer one is wider by sqrt(1 + excess / air), and so is its reach, by its most excess: by the
        // same reach a flame's plume of 900 K ended at 0.05 of its axis, a step of 45 K
        constexpr auto LeastHeight = static_cast<Float>(0.02);
        constexpr auto ReachPerHeight = static_cast<Float>(0.5);
        constexpr auto Ln2 = static_cast<Float>(0.6931471805599453);
    }

    HeatPlumes::HeatPlumes(const std::span<const HeatPlume> plumes, const Float air, const Float unitsPerMeter)
        : metersPerUnit(One<Float>() / unitsPerMeter), leastHeight(LeastHeight * unitsPerMeter),
          reciprocalAir(One<Float>() / air)
    {
        const auto density = DensityKelvins / air;
        const auto excessOfWatt =
            ExcessFactor * std::cbrt(air / (Gravity * HeatCapacity * HeatCapacity * density * density));
        const auto speedOfWatt = SpeedFactor * std::cbrt(Gravity / (HeatCapacity * density * air));
        for (const auto& plume : plumes)
        {
            if (!(plume.power > Zero<Float>()) || !(plume.excess > Zero<Float>()))
            {
                continue;
            }
            const auto lane = sources.size() % Float8::SIZE;
            if (lane == Zero<ASizeT>())
            {
                blocks.emplace_back();
            }
            auto& block = blocks.back();
            const auto root = std::cbrt(plume.power);
            const auto origin = OriginPerDiameter * plume.diameter
                + OriginPerPower * std::pow(plume.power / Kilowatt, OriginExponent);
            block.x[lane] = x(plume.top);
            block.z[lane] = z(plume.top);
            block.top[lane] = y(plume.top);
            block.origin[lane] = y(plume.top) + origin * unitsPerMeter;
            block.warmth[lane] = excessOfWatt * root * root;
            block.speed[lane] = speedOfWatt * root;
            block.most[lane] = plume.excess;
            // (the warmest its axis gets: the source's excess, or the fit's at the least height)
            const auto warmest = min(
                plume.excess,
                excessOfWatt * root * root * std::pow(LeastHeight, static_cast<Float>(-5.0 / 3.0))
            );
            block.reach[lane] = ReachPerHeight * std::sqrt(One<Float>() + warmest / air);
            sources.push_back(plume.source);
        }
    }

    ASizeT HeatPlumes::size() const noexcept
    {
        return sources.size();
    }

    ASizeT HeatPlumes::blockCount() const noexcept
    {
        return blocks.size();
    }

    const Float4& HeatPlumes::source(const ASizeT plume) const noexcept
    {
        return sources[plume];
    }

    PlumeAir HeatPlumes::at(const ASizeT blockIndex, const Float4& point) const noexcept
    {
        const auto& block = blocks[blockIndex];
        const auto height = Float8(y(point)) - block.origin;
        const auto acrossX = Float8(x(point)) - block.x;
        const auto acrossZ = Float8(z(point)) - block.z;
        const auto distanceSquared = acrossX * acrossX + acrossZ * acrossZ;
        // (by the height that the profile below takes: below the least one, and under a point's origin, which lies
        // above it, the plume is as wide as there, not a cone turned over that ends in the origin)
        const auto reach = max(height, Float8(leastHeight)) * block.reach;
        const auto within = (Float8(y(point)) > block.top) & (distanceSquared < reach * reach);
        // (a branch: most points are in no plume, and the rest takes two logarithms' worth of exponentials)
        if (!anyTrue(within))
        {
            return {};
        }
        const auto meters = max(height * Float8(metersPerUnit), Float8(LeastHeight));
        const auto logarithm = log(meters);
        const auto centre = min(block.warmth * exp(logarithm * Float8(static_cast<Float>(-5.0 / 3.0))), block.most);
        const auto halfWidth =
            Float8(WidthPerHeight) * sqrt(One<Float8>() + centre * Float8(reciprocalAir)) * meters;
        const auto profile = exp(
            distanceSquared * Float8(-Ln2 * metersPerUnit * metersPerUnit) / (halfWidth * halfWidth)
        );
        const auto rising = block.speed * exp(logarithm * Float8(static_cast<Float>(-1.0 / 3.0)));
        return {
            select(within, centre * profile, Zero<Float8>()), select(within, rising * profile, Zero<Float8>())
        };
    }
}
