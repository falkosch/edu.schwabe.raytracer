#include "raytracing/shading/sky/clouds/Precipitation.h"
#include "../../../../stdafx.h"

#include <cmath>

namespace raytracer::sky
{
    namespace
    {
        // What of a kind falls at 1 mm/h: how much light it takes per metre and by which power of the rate that grows,
        // how fast it falls (m/s) and over how many metres dry air takes it up
        struct Falling
        {
            Float extinction;
            Float power;
            Float speed;
            Float length;
        };

        // Ice takes 3 / 2 of its volume in the air per the effective radius (m) of its crystals
        [[nodiscard]] constexpr Float extinctionOfIce(const double speed, const double radius) noexcept
        {
            constexpr auto Density = 917.0;
            return static_cast<Float>(1.5 / 3600.0 / speed / (Density * radius));
        }

        // Rain: twice the drops' cross section, of Marshall and Palmer's distribution of their sizes (0.36 R^0.63 per
        // km; Atlas 1953 measured as much in thunderstorms). What it loses by Kessler's evaporation (as Klemp and
        // Wilhelmson 1978 have it) in air of 65 % relative humidity at 12 degrees: 1 mm/h loses half over the first km
        constexpr Falling Rain{
            static_cast<Float>(0.365e-3), static_cast<Float>(0.63), static_cast<Float>(6), static_cast<Float>(3500)
        };
        // Flakes of 0.15 mm: a visibility of about a km at 1 mm/h
        constexpr Falling Snow{
            extinctionOfIce(1.0, 150e-6), static_cast<Float>(1), static_cast<Float>(1), static_cast<Float>(3500)
        };
        // In the cold air up there hardly anything takes them up (an assumption: a km or two for the hundredths of a
        // mm/h that fall from cirrus)
        constexpr Falling Crystals{
            extinctionOfIce(0.7, 60e-6), static_cast<Float>(1), static_cast<Float>(0.7), static_cast<Float>(12000)
        };

        [[nodiscard]] const Falling& fallingOf(const Precipitation::Kind kind) noexcept
        {
            return kind == Precipitation::Kind::Rain ? Rain : kind == Precipitation::Kind::Snow ? Snow : Crystals;
        }
    }

    Precipitation::Precipitation(const Kind kind, const Float rate, const Float base, const Float windSpeed) noexcept
    {
        if (!(rate > Zero<Float>()) || !(base > Zero<Float>()))
        {
            return;
        }
        const auto& falling = fallingOf(kind);
        extinction = falling.extinction * std::pow(rate, falling.power);
        // by that evaporation the amount that falls is (1 - depth / length)^2.2 of that at the base, the length by the
        // rate to the power 0.45
        const auto dry = falling.length * std::pow(rate, static_cast<Float>(0.45));
        length = min(dry, base);
        perLength = One<Float>() / dry;
        // the wind falls to nothing at the ground as the height does
        bend = Half<Float>() * max(windSpeed, Zero<Float>()) / (base * falling.speed);
    }

    Float Precipitation::reach() const noexcept
    {
        return length;
    }

    Float Precipitation::most() const noexcept
    {
        return extinction;
    }

    Float8 Precipitation::left(const Float8& depths) const noexcept
    {
        // (the amount's power for the light it takes, 0.63 of 2.2, near enough 1.5)
        const auto share = clamp(One<Float8>() - depths * Float8(perLength), Zero<Float8>(), One<Float8>());
        return share * sqrt(share);
    }

    Float8 Precipitation::behind(const Float8& depths) const noexcept
    {
        return depths * depths * Float8(bend);
    }
}
