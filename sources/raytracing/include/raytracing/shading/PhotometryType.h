#pragma once

namespace raytracer
{
    // The sphere of angles an IES LM-63 file lists its candela values by (its numbers for them). C turns about the
    // luminaire's axis (the vertical one of a downlight): the vertical angle from the axis, the horizontal one around
    // it. B and A list floodlights' and headlights' beams around the axis, as latitude and longitude: B about the
    // horizontal line across the beam (the horizontal angle is the latitude towards the side, the vertical one turns
    // about the line), A about the upright one (the vertical angle is the latitude upwards, the horizontal one turns
    // about the line).
    enum class PhotometryType
    {
        C = 1,
        B = 2,
        A = 3
    };
}
