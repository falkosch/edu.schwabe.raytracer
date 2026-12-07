#pragma once

namespace raytracer
{
    // How a surface with mean free paths (SurfaceShading::subsurface) scatters the light inside
    enum class SubsurfaceMethod
    {
        // a reflectance profile of the distance along the surface (brdf::BurleyProfile): few samples, little noise,
        // but as if the object were flat and thick everywhere
        Profile,
        // a random walk through the object (Raytracer::traceSubsurfaceWalk): right for any shape, light passes
        // through thin parts, more noise
        RandomWalk,
    };
}
