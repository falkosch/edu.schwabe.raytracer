#pragma once

#include "Color.h"
#include "SpotBarnDoorsModel.h"
#include "SpotFilter.h"
#include "SpotGoboModel.h"
#include "SpotOutlineModel.h"

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The luminaire of a spot light: an emitter inside a closed black hull whose only opening is the shutter, the length
    // in front of it, both facing the spot's target. The beam and its soft edge follow from the sizes: all of the
    // emitter shows up to the beam angle, tan = (shutter - emitter) / length, none of it beyond the field angle,
    // tan = (shutter + emitter) / length (radii or half sizes). An emitter of radius 0 (or a side 0) is a point: a
    // hard-edged cone.
    struct SpotModel
    {
        SpotOutlineModel emitter{
            SpotOutlineShape::Disc, static_cast<Float>(0.02), Float2(static_cast<Float>(0.04))
        };
        SpotOutlineModel shutter{SpotOutlineShape::Disc, static_cast<Float>(0.1), Float2(static_cast<Float>(0.2))};
        Float length{static_cast<Float>(0.2)};

        // the filter in the shutter, and a honeycomb's cut-off angle in degrees from the axis
        SpotFilter filter{SpotFilter::Passthrough};
        Float cutoffAngle{static_cast<Float>(30)};

        // A colour gel in the shutter (its colour as picked: a transmission per channel, its own luminance counts: it
        // takes light away), or none
        std::optional<Color> gel{};

        // A gobo, or none
        std::optional<SpotGoboModel> gobo{};

        // A mirror lining the hull (its reflectance per bounce, a colour as picked), or none: the black hull
        std::optional<Color> reflector{};

        // A lens in the shutter (a profile spot): the distance along the axis in front of the shutter where it projects
        // the emitter's outline sharp (its focus), or none. Tilted with the shutter, it turns the plane of that sharp
        // image.
        std::optional<Float> focus{};

        // Barn doors in front of the shutter, or none
        std::optional<SpotBarnDoorsModel> barnDoors{};

        // The shutter's tilt against the emitter in degrees: about its side u, then about its side v (0, 0 for a
        // shutter parallel to the emitter)
        Float2 tilt{};

        // Whether its housing shows (a black body from the emitter's outline to the shutter's, seen by the camera and
        // in mirrors, casting shadows of other lights) or only its glowing opening
        bool housing{false};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const SpotModel& other) const noexcept;
    };
}
