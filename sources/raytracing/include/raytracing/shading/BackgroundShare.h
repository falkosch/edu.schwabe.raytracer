#pragma once

#include "PortalView.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    class EnvironmentLight;
    class SceneShader;

    // What a ray keeps of the background it finds, where the hit it left takes that light by shadow rays too
    // (Raytrace::backgroundShare): a diffuse or glossy ray, and the rays that carry it on through transmissive
    // surfaces, which the hit's shadow rays pass straight. An environment light's shadow rays and the ray share the
    // light of the ray's direction (multiple importance sampling, SceneShader::environmentWeight: the shadow rays'
    // density that of the environment's brightness, mixed with that of the portals the hit sees, as
    // SceneShader::sampleEnvironmentLight has it); the discs of directional lights are their shadow rays' alone.
    struct BackgroundShare
    {
        // The environment that lights the hit by shadow rays (nullptr: none), and how many of them the weights count
        // (0: none, as at a hit seen from inside its object)
        const EnvironmentLight* environment;
        ASizeT lightSamples;
        // How many rays of the ray's kind the hit traces, and the density per solid angle of the ray's direction
        // among them
        ASizeT rays;
        Float rayDensity;
        // The unit direction the ray left the hit in
        Float4 direction;
        // The environment's portals as the hit sees them
        PortalView portals;

        // The share of the rays that leave the point of a surface with the unit shading normal, which the scene's
        // environment lights by up to lightSamples shadow rays
        BackgroundShare(
            const SceneShader& scene, const Float4& point, const Float4& normal, ASizeT lightSamples, ASizeT rays
        ) noexcept;

        // The ray's share of the background's radiance: 1 less the shadow rays' weight
        [[nodiscard]] Float weight() const noexcept;
    };
}
