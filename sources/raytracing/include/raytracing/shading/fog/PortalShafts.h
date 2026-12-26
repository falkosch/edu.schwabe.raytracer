#pragma once

#include "raytracing/common/LaneBlocks.h"
#include "raytracing/shading/EnvironmentPortals.h"

#include <primitives.h>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Where along a ray in a room a distant light (the sun) comes in through the environment's portals: the parts of
    // the ray in the shafts of light behind them, and those behind any portal, outside of the room (PortalView). Only
    // the picks of the fog's samples go by it (FogRow): elsewhere the light may still come through an opening without a
    // portal.
    struct PortalShafts
    {
        // two parts per portal
        static constexpr ASizeT Capacity = 2 * EnvironmentPortals::MaxPortals;

        ASizeT count{};
        LaneBlocks<Capacity> froms;
        LaneBlocks<Capacity> tos;

        // The parts of the ray between the distances. toLight: the unit direction to the light; spread: the tangent of
        // its angular radius, by which a shaft widens on its way
        PortalShafts(
            const EnvironmentPortals& portals, const Float4& toLight, Float spread, const Ray& ray, Float from,
            Float to
        ) noexcept;

        // Which of the distances lie in one of them
        [[nodiscard]] Float8::VectorBoolType contain(const Float8& distances) const noexcept;
    };
}
