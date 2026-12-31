#pragma once

#include "CloudKind.h"

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // A layer of clouds as it is generated (CloudLayer), in metres
    struct CloudLayerParameters
    {
        CloudKind kind{CloudKind::Cumulus};
        UInt_32 seed{One<UInt_32>()};
        // The share of the sky that it covers, seen from below: 0 to 1
        Float cover{Half<Float>()};
        // Its base above the ground and how thick it is
        Float height{static_cast<Float>(1200)};
        Float thickness{static_cast<Float>(1500)};
        // How large its clouds are
        Float size{static_cast<Float>(1500)};
        // The distance over which light falls to 1/e in the middle of its clouds
        Float distance{static_cast<Float>(25)};
        // Where the wind blows (a unit direction in x and z), and how far it has carried them
        Float2 wind{OneX<Float2>()};
        Float drift{};
        // What falls from them (Precipitation), in mm of water per hour, and the wind's speed (m/s), which it hangs
        // behind
        Float rain{};
        Float windSpeed{};
    };
}
