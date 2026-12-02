#pragma once

namespace raytracer
{
    // Where a spot light's gobo (SpotLightGeometry::gobo) sits
    enum class SpotGoboPlane
    {
        // in the gate, over the emitter: a lens projects it sharp at its focus, without a lens it shapes the emitter
        Gate,
        // in the shutter's plane: a point emitter casts it as a sharp shadow
        Shutter,
    };
}
