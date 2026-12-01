#pragma once

#include "Color.h"
#include "LightType.h"
#include "SpotModel.h"

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A light as the user sees it: the fields of its type apply. Sphere and box lights show as glowing objects.
    //
    // Its brightness is how bright it lights a white surface: a point or sphere light of brightness 1 lights a white
    // surface facing it at the distance 1 to white (1.0 before exposure), falling off with the square of the distance;
    // a directional light of brightness 1 lights a white surface facing it to white everywhere. A box light emits the
    // same light in all as a point light of its brightness, spread over its emitting faces. So resizing a sphere or box
    // light keeps the light it gives: only its shadows soften and its glow dims or brightens. A spot light's bare emitter
    // (without hull) lights a white surface facing it on its axis at the distance 1 to white, like a point light of its
    // brightness; hull and shutter only take light away, and resizing the emitter keeps its light.
    struct LightModel
    {
        std::string name;
        std::string description;
        LightType type{LightType::Point};

        // Point, sphere, box and spot lights (a spot's shutter's center)
        Float3 position{};

        // Directional lights: towards the light (any length), and the angular radius in degrees (0 for hard shadows)
        Float3 direction{0.f, 1.f, 0.f};
        Float angularRadius{};

        // Its chromaticity (the colour's own luminance doesn't count) and brightness
        Color color{};
        Float brightness{1.f};

        // Sphere lights
        Float radius{0.1f};

        // Box lights: the full size along its axes (0 along one axis for a rectangle glowing from both sides), the
        // rotation in degrees about x, y and z (as objects rotate) and the faces that glow, faceBit for each
        Float3 size{1.f, 1.f, 1.f};
        Float3 rotation{};
        UInt_32 emittingFaces{AllFaces};

        // Spot lights: the point it aims at (it stays when the light moves), the roll in degrees about its axis (the
        // rectangles' sides) and the luminaire
        Float3 target{};
        Float roll{};
        SpotModel spot{};

        static constexpr UInt_32 AllFaces = 0x3fu;

        // The bit of a box light's face: axis 0, 1, 2 (x, y, z), the positive or the negative side
        static constexpr UInt_32 faceBit(const ASizeT axis, const bool positive) noexcept
        {
            return 1u << (2u * static_cast<UInt_32>(axis) + (positive ? 1u : 0u));
        }

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        bool operator==(const LightModel& other) const;
    };
}
