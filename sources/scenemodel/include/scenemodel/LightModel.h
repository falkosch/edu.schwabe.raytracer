#pragma once

#include "Color.h"
#include "FormModel.h"
#include "LightTextureModel.h"
#include "LightType.h"
#include "PhotometricOpeningModel.h"
#include "SpotModel.h"

#include <vectorization.h>

#include <optional>
#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A light as the user sees it: the fields of its type apply. Sphere, box and spot lights show as glowing objects.
    //
    // Its brightness is how bright it lights a white surface: a point or sphere light of brightness 1 lights a white
    // surface facing it at the distance 1 to white (1.0 before exposure), falling off with the square of the distance;
    // a directional light of brightness 1 lights a white surface facing it to white everywhere. A box light emits the
    // same light in all as a point light of its brightness, spread over its emitting faces (a disc, tube or form light
    // over its glowing area; what a ring shines at itself doesn't count). So resizing a sphere or box
    // light keeps the light it gives: only its shadows soften and its glow dims or brightens. A spot light's bare emitter
    // (without hull) lights a white surface facing it on its axis at the distance 1 to white, like a point light of its
    // brightness; hull and shutter only take light away, and resizing the emitter keeps its light. A photometric
    // light's opening keeps the light it sends far away whatever its size.
    struct LightModel
    {
        std::string name;
        std::string description;
        LightType type{LightType::Point};

        // Directional lights' angular radius, box lights' glowing faces, and spot and photometric lights' roll (each
        // with the light's other members below)
        Float angularRadius{};
        UInt_32 emittingFaces{AllFaces};
        Float roll{};

        // Point, sphere, box and spot lights (a spot's shutter's center)
        Float3 position{};

        // Directional lights: towards the light (any length), and the angular radius in degrees (0 for hard shadows);
        // where the light shows in the scene (UX only, it lights from its direction everywhere): an anchor that the
        // overlay draws its box and direction at and that picks it as a point light's box, or none (only the explorer
        // selects it)
        Float3 direction{OneY<Float3>()};
        std::optional<Float3> anchor{};

        // Its chromaticity (the colour's own luminance doesn't count) and brightness
        Color color{};
        Float brightness{One<Float>()};

        // A colour gel in front of it (its colour as picked: a transmission per channel, its own luminance counts: it
        // takes light away), or none. The light's spectrum takes the gel's reflectance spectrum
        std::optional<Color> gel{};

        // Sphere, disc and tube lights
        Float radius{static_cast<Float>(0.1)};

        // Tube lights: the full length along their axis (y before the rotation); disc lights: whether both sides glow
        // (else the front, +y before the rotation)
        Float length{One<Float>()};
        bool twoSided{false};

        // Directional lights with an angular radius: whether their disc shows in the background, a sun's (its light
        // spread evenly over the disc, seen by the camera and in mirrors), whatever the background is
        bool showsDisc{false};

        // Box lights: the full size along its axes (0 along one axis for a rectangle glowing from both sides), the
        // rotation in degrees about x, y and z (as objects rotate; also a disc's, a tube's and a form's) and the faces
        // that glow, faceBit for each
        Float3 size{One<Float3>()};
        Float3 rotation{};

        // Spot lights: the point it aims at (it stays when the light moves), the roll in degrees about its axis (the
        // rectangles' sides) and the luminaire, which shows as its glowing opening or its housing; photometric lights
        // aim and roll the same way (their nadir at the target, the plane C = 0 along the side u)
        Float3 target{};
        SpotModel spot{};

        // Form lights: an object's form (no plane) and its scale along its axes before the rotation; a disc glows from
        // its front (+y). Meshes and CSG forms of more than raytracer::FacetEmitter::MaxFacets facets light by a tree
        // of them (raytracer::FacetTreeEmitter).
        FormModel form{FormModel::of(FormKind::Torus)};
        Float3 scale{One<Float3>()};

        // Photometric lights: the profile data/ies/<profile>.ies; its brightest direction lights a white surface facing
        // it at the distance 1 to the brightness, as a point light does, times the lamp's share at the light's tilt
        // from straight down where the file has tilt data. With an opening it has a size (soft shadows, a luminaire
        // that shows); without one it is a point
        std::string profile{};
        PhotometricOpeningModel opening{};

        // Box, disc, tube and form lights: images on the glowing surface (none by default)
        LightTextureModel texture{};

        // Box, disc and tube lights: a honeycomb grid in front of the glowing surface (a softbox's), which narrows the
        // light by the direction: its cut-off angle from a face's normal along the face's sides (on a tube's side
        // along and around its axis), in degrees; 0 for none. It only takes light away
        Float honeycomb{};

        // Box, disc, tube and form lights: how the glow falls off towards the surface's edge as seen, a light bulb's:
        // the radiance goes with the cosine of the angle to the surface's normal to this power, the light's power stays.
        // 0 for an even glow
        Float falloff{};

        // The lumens it gives per watt, above 0: what doesn't leave it as light warms it, or leaves it as infrared (a
        // candle's 0.3, a light bulb's 15, an LED's 100). None: what its colour's lamp has (lampEfficacy)
        std::optional<Float> efficacy;

        // Its glowing object's temperature in degrees Celsius, all that a thermal camera sees of a light: the lamp's
        // glass or the housing, not what glows inside. None: what its power makes of it in the air (lampPower)
        std::optional<Float> temperature;

        static constexpr UInt_32 AllFaces = 0x3fu;

        // The bit of a box light's face: axis 0, 1, 2 (x, y, z), the positive or the negative side
        [[nodiscard]] static constexpr UInt_32 faceBit(const ASizeT axis, const bool positive) noexcept
        {
            return 1u << (2u * static_cast<UInt_32>(axis) + (positive ? 1u : 0u));
        }

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const LightModel& other) const noexcept;
    };
}
