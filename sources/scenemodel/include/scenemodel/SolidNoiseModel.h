#pragma once

#include <raytracing/common/noise/NoiseShape.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // A noise that fills the space of the object (raytracer::SolidNoiseShader): no texture coordinates, no seam, and
    // its lengths are the scene's. Or one that follows a tree's branches
    struct SolidNoiseModel
    {
        // The largest number of octaves and seed (the smallest are 1 and 0)
        static constexpr int MaxOctaves = 8;
        static constexpr int MaxSeed = 1 << 30;

        // How large its largest features are along the object's axes (scene units, above 0): the same for lumps, a
        // longer one for grooves along that axis, as bark has them
        Float3 size{static_cast<Float>(0.2)};
        // Rounded hills and hollows, or sharp ridges between hollows
        raytracer::NoiseShape shape{raytracer::NoiseShape::Smooth};
        // How many sizes of features lie on each other, each half as large as the one before (1 to MaxOctaves), and how
        // strong each is as a share of the one before, 0 (the largest alone) to 1 (all as strong)
        int octaves{4};
        Float detail{Half<Float>()};
        // Another pattern
        int seed{1};
        // Wound around a tube by its texture coordinates (raytracer::TubeNoiseShader), as a tree's trunk and branches
        // have them: the sizes hold on one of this radius (scene units, above 0), y along it. None: along the object's
        // axes
        std::optional<Float> tubeRadius{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const SolidNoiseModel& other) const noexcept;
    };
}
