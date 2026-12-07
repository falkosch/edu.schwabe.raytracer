#pragma once

namespace scenemodel
{
    // How a material with scattering lengths scatters the light inside (MaterialModel::subsurfaceMethod)
    enum class ScatteringMethod
    {
        // by a reflectance profile along the surface: little noise, but as if the object were flat and thick everywhere
        Profile,
        // by a random walk through the object: right for any shape, light passes through thin parts, more noise
        RandomWalk,
    };
}
