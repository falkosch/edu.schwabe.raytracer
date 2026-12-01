#pragma once

#include "SpotFilter.h"
#include "SpotOutlineModel.h"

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
        SpotOutlineModel emitter{SpotOutlineShape::Disc, 0.02f, {0.04f, 0.04f}};
        SpotOutlineModel shutter{SpotOutlineShape::Disc, 0.1f, {0.2f, 0.2f}};
        Float length{0.2f};

        // the filter in the shutter, and a honeycomb's cut-off angle in degrees from the axis
        SpotFilter filter{SpotFilter::Passthrough};
        Float cutoffAngle{30.f};

        // Whether its housing shows (a black body from the emitter's outline to the shutter's, seen by the camera and
        // in mirrors, casting shadows of other lights) or only its glowing opening
        bool housing{false};

        bool operator==(const SpotModel& other) const = default;
    };
}
