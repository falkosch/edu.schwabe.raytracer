#pragma once

namespace scenemodel
{
    // What a spot light's shutter does to the light that leaves through it
    enum class SpotFilter
    {
        // nothing: only the hull blocks the light
        Passthrough,
        // a honeycomb (anti-glare): its cells let less light pass the farther it leaves off the axis, none beyond its
        // cut-off angle
        Honeycomb,
    };
}
