#pragma once

#include "ClearingModel.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    struct LandscapeCutModel;

    // A landscape that a seed generates (raytracer::generateLandscape): hills that rise while rivers wear them down, as
    // a solid block around the y axis, its sides along x and z, the sea at y = 0. What lies on it by height and slope,
    // snow, rock or grass, is its material's (ChannelKind::Layers), its water an object of its own
    struct LandscapeModel
    {
        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        // The most grid cells along the longer side
        static constexpr int MaxResolution = static_cast<int>(raytracer::LandscapeParameters::MaxResolution);

        // Another landscape
        int seed{1};
        // The sides along x and z (above 0)
        Float2 size{static_cast<Float>(10)};
        // How high the ground would rise without rivers: they take their share, so its highest point lies lower
        Float height{static_cast<Float>(1.5)};
        // How far apart the largest hills are (above 0)
        Float featureSize{static_cast<Float>(5)};
        // How strong each size of hills is, as a share of the one twice as large, 0 (the largest alone) to 1
        Float roughness{Half<Float>()};
        // How much of the ground is ridges between round valleys, 0 (hills and hollows alike) to 1
        Float ridges{Half<Float>()};
        // How far the hills are pushed about sideways, in their sizes
        Float warp{static_cast<Float>(0.1)};
        // Over which width the ground sinks to the sea towards the edges: an island; 0: cut off as it stands
        Float edge{};
        // How long the rivers wear the ground down while it rises, times how strong they are: 0 not at all, about 1
        // cuts valleys, 10 leaves low hills
        Float erosion{One<Float>()};
        // The slope up to which the ground holds, in degrees: 30 to 45 for scree, 90 for rock that stands upright
        Float steepest{static_cast<Float>(40)};
        // How far the block reaches below its lowest ground
        Float depth{Half<Float>()};
        // The grid cells along the longer side (1 to MaxResolution)
        int resolution{256};
        std::vector<ClearingModel> clearings;
        // What is taken out of it, side by side
        std::vector<LandscapeCutModel> cuts;

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const LandscapeModel& other) const noexcept;
    };
}

// the cuts' type, complete wherever a landscape is copied or compared
#include "FormModel.h"
