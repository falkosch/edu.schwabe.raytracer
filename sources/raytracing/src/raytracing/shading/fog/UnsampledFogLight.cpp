#include "raytracing/shading/fog/UnsampledFogLight.h"
#include "../../../stdafx.h"

#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/fog/LightFluence.h"

#include <shading/sampling.h>
#include <shading/tangent_frame.h>

#include <algorithm>
#include <array>
#include <limits>

namespace raytracer
{
    namespace
    {
        constexpr auto PlaceSeed = UInt_32{0x9101u};
        constexpr auto LightPointSeed = UInt_32{0x9102u};
        constexpr auto FacetSeed = UInt_32{0x9103u};

        // About how large the light is: 1 for a point
        [[nodiscard]] Float sizeOf(const FogLight& light) noexcept
        {
            const auto size = std::max(vectorization::sqrt(light.sizeSquared), light.coneRadius);
            return size > Zero<Float>() ? size : One<Float>();
        }

        // The point at the distance across the axis z of the frame, turned around it by the share of a turn, and the
        // distance along it
        [[nodiscard]] Float4 pointAt(
            const Float4& middle, const MFloat4x4& frame, const Float across, const Float along, const Float turn
        ) noexcept
        {
            Float4 sines, cosines;
            sincos(Float4(turn * Two<Float>() * Pi<Float>()), sines, cosines);
            const auto around = blend<false, true, false, false>(cosines, sines) * Float4(across);
            const auto offset = blend<false, false, true, true>(around, zeroW(Float4(along)));
            return blend<false, false, false, true>(middle + offset * frame, One<Float4>());
        }

        // What the light sends to the point per colour channel, per its emittance; index: which of its points' samples
        [[nodiscard]] Float4
        fluenceAt(const LightInfo& light, const bool traced, const Float4& point, const ASizeT index) noexcept
        {
            Float8 xiX, xiY;
            sequencePoints2D(sequenceOffset2D(LightPointSeed), index * Float8::SIZE, xiX, xiY);
            const auto fluence = LightFluence::sample(
                light, traced, point, xiX, xiY, sequencePoints1D(FacetSeed, index * Float8::SIZE), Half<Float>()
            );
            if (!(fluence.factor > Zero<Float>()))
            {
                return Zero<Float4>();
            }
            auto color = Float4(fluence.factor);
            if (fluence.colored)
            {
                color *= fluence.color / max(max3v(fluence.color), Float4(std::numeric_limits<Float>::min()));
            }
            for (auto bounce = Zero<ASizeT>(); bounce < fluence.bounces; ++bounce)
            {
                color *= light.spot->hullReflectance;
            }
            return zeroW(color);
        }

        // A mirrored hull's light, whose bounds are all in front of its shutter: a cone as wide as its light far away,
        // to a twentieth of the brightest, its core so that it has half of the brightest where the light has it
        void fitCone(const LightInfo& light, FogLight& fogLight) noexcept
        {
            constexpr ASizeT Angles = 16;
            constexpr ASizeT Turns = 4;
            constexpr auto Edge = static_cast<Float>(0.05);
            constexpr auto Far = static_cast<Float>(32);
            const auto distance = Far * sizeOf(fogLight);
            const auto frame = tangentFrame(fogLight.axis);
            const auto step = Half<Float>() * Pi<Float>() / static_cast<Float>(Angles);
            std::array<Float, Angles> seen{};
            auto most = Zero<Float>();
            for (auto angle = Zero<ASizeT>(); angle < Angles; ++angle)
            {
                Float4 sines, cosines;
                sincos(Float4((static_cast<Float>(angle) + Half<Float>()) * step), sines, cosines);
                for (auto turn = Zero<ASizeT>(); turn < Turns; ++turn)
                {
                    // (turned further from angle to angle)
                    const auto share = (static_cast<Float>(turn)
                        + static_cast<Float>(angle % Turns) / static_cast<Float>(Turns)) / static_cast<Float>(Turns);
                    const auto point = pointAt(
                        fogLight.opening, frame, distance * x(sines), distance * x(cosines), share
                    );
                    seen[angle] += max3(fluenceAt(light, fogLight.traced, point, angle * Turns + turn));
                }
                most = std::max(most, seen[angle]);
            }
            if (!(most > Zero<Float>()))
            {
                return;
            }
            // the outermost angles with that much of it
            const auto reachOf = [&](const Float share)
            {
                auto outermost = Zero<ASizeT>();
                for (auto angle = Zero<ASizeT>(); angle < Angles; ++angle)
                {
                    outermost = seen[angle] >= share * most ? angle : outermost;
                }
                return std::tan(std::min(
                    (static_cast<Float>(outermost) + One<Float>()) * step, static_cast<Float>(Angles - 1) * step
                ));
            };
            fogLight.cone = true;
            fogLight.coneRadius = sizeOf(fogLight);
            fogLight.coneSlope = reachOf(Edge);
            fogLight.coreSlope = Two<Float>() * reachOf(Half<Float>()) - fogLight.coneSlope;
        }

        [[nodiscard]] Float4 meanShare(const LightInfo& light, const FogLight& unit) noexcept
        {
            // points at 4 distances, each twice as far from the light as the one before, 16 of them across its bounds
            // (5 to 70 microseconds for a spot, 2 milliseconds for a mirrored pyramid; 8 are up to 13 % off)
            constexpr ASizeT Distances = 4;
            constexpr ASizeT Directions = 16;
            const auto placeOffset = sequenceOffset2D(PlaceSeed);
            const auto size = sizeOf(unit);
            const auto middle = unit.frontOnly ? unit.opening : unit.center;
            const auto axis = unit.frontOnly ? unit.axis : OneY<Float4>();
            const auto frame = tangentFrame(axis);
            auto sent = Zero<Float4>();
            auto expected = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < Distances * Directions; ++index)
            {
                const auto distance = size * static_cast<Float>(ASizeT{4} << (index % Distances));
                const auto xi = sequencePoint2D(placeOffset, index);
                // across a cone at its height, else over the directions in front of the light or all of them
                const auto coneRadius = unit.coneRadius + unit.coneSlope * (distance - unit.start);
                const auto cosine = unit.frontOnly ? x(xi) : One<Float>() - Two<Float>() * x(xi);
                const auto across = unit.cone
                    ? coneRadius * vectorization::sqrt(x(xi))
                    : distance * vectorization::sqrt(max(One<Float>() - sqr(cosine), Zero<Float>()));
                const auto point = pointAt(middle, frame, across, unit.cone ? distance : distance * cosine, y(xi));
                const auto weight = sqr(unit.cone ? coneRadius : distance);
                const auto fromCenter = zeroW(point - unit.center);
                expected += weight * unit.power * x1(unit.sharesAt(Ray(point, axis), Zero<Float8>()))
                    / (dot3(fromCenter, fromCenter) + unit.sizeSquared);
                sent += fluenceAt(light, unit.traced, point, index) * Float4(weight);
            }
            return expected > Zero<Float>() ? sent / Float4(expected) : Zero<Float4>();
        }
    }

    void UnsampledFogLight::add(
        const LightInfo& light, const ASizeT index, std::vector<UnsampledFogLight>& lights
    )
    {
        std::vector<FogLight> units;
        FogLight::addUnits(light, index, units);
        for (auto& unit : units)
        {
            if (!light.isSpot() && !light.surface)
            {
                lights.push_back({unit, One<Float4>()});
                continue;
            }
            if (light.isSpot() && !unit.cone)
            {
                fitCone(light, unit);
            }
            const auto share = meanShare(light, unit);
            if (max3(share) > Zero<Float>())
            {
                lights.push_back({unit, share});
            }
        }
    }
}
