#pragma once

#include "GroundPit.h"
#include "LevelClearing.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // What a landscape is generated from (generateLandscape), in its own space: around the y axis, its rivers' sea at
    // y = 0
    struct LandscapeParameters
    {
        // The most grid cells along its longer side: a mesh of 33.6 million facets, 5.9 GB
        static constexpr UInt_32 MaxResolution = 4096;

        UInt_32 seed{1};
        // The sides along x and z
        Float2 size{static_cast<Float>(10)};
        // How high the ground rises before the rivers take their share: two deviations of the noise reach from 0 to it
        Float height{static_cast<Float>(1.5)};
        // How far apart the largest hills are
        Float featureSize{static_cast<Float>(5)};
        // How strong each octave of smaller hills is, as a share of the one before
        Float roughness{Half<Float>()};
        // How much of it is ridges between round valleys, 0 (hills and hollows alike) to 1
        Float ridges{Half<Float>()};
        // How far the hills are pushed about sideways, in their sizes
        Float warp{static_cast<Float>(0.1)};
        // Over which width the ground sinks to 0 towards the edges; 0: cut off as it stands
        Float edge{};
        // How far rivers wear the ground down while it rises: the stream power law's k times the time. 0: not at all
        Float erosion{One<Float>()};
        // The slope in degrees up to which the ground holds: steeper, it falls. From 90 on it holds all
        Float steepest{static_cast<Float>(40)};
        // How far the block reaches below its lowest ground
        Float depth{Half<Float>()};
        // The grid cells along its longer side
        UInt_32 resolution{256};
        // How many of those cells along each axis its mesh takes as one: above 1 the same hills and rivers in a rough
        // mesh, which is there sooner
        UInt_32 coarseness{1};
        std::vector<LevelClearing> clearings;
        // Where trees tore their roots out of it, after the clearings
        std::vector<GroundPit> pits;

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const LandscapeParameters& other) const noexcept;
    };
}
