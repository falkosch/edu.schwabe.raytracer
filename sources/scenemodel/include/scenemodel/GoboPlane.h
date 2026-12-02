#pragma once

namespace scenemodel
{
    // Where a spot light's gobo sits
    enum class GoboPlane
    {
        // in the gate, over the emitter: a lens projects it sharp at its focus
        Gate,
        // in the shutter's plane: a point emitter casts it as a sharp shadow
        Shutter,
    };
}
