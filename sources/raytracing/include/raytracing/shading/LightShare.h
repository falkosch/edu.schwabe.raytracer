#pragma once

#include "PortalView.h"
#include "SceneShader.h"

#include <optional>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    class EnvironmentLight;
    struct Raytrace;
    struct SceneIntersection;

    // What a ray keeps of the light it finds, where the hit it left takes that light by shadow rays too
    // (Raytrace::lightShare): a diffuse or glossy ray, and the rays that carry it on through transmissive surfaces,
    // which the hit's shadow rays pass straight.
    // - The background: an environment light's shadow rays and the ray share the light of the ray's direction
    //   (multiple importance sampling, SceneShader::environmentWeight: the shadow rays' density that of the
    //   environment's brightness, mixed with that of the portals the hit sees, as
    //   SceneShader::sampleEnvironmentLight has it); the discs of directional lights are their shadow rays' alone.
    // - An area light's emitter behind transmissive surfaces: the shadow rays' alone for a diffuse ray; a glossy
    //   ray shares it with them by the density of the emitter's point as its hit sees it
    //   (SceneShader::lightPointDensity), as the glossy ray that finds the emitter straight does at its hit
    //   (Raytrace::weighsEmitters).
    struct LightShare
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

        // The hit of glossy rays that weigh the emitters they find against the area lights' shadow rays there
        // (emitterSampler is nullptr for rays that take nothing of emitters: diffuse rays, a lobe that doesn't
        // reflect, a render without shadow rays): the scene, the hit's incident ray, the hit, the cutoff of its
        // lights, how many shadow rays an area light takes there, and the light whose emitter the hit's rays found
        // last, as the hit sees it (the hit's own: most of its rays find the same one)
        const SceneShader* scene;
        const Raytrace* incidentRay;
        const SceneIntersection* intersection;
        Float4 lightCutoff;
        ASizeT emitterSamples;
        std::optional<SceneShader::LightPointSampler>* emitterSampler;

        // The share of the rays that leave the point of a surface with the unit shading normal, which the scene's
        // environment lights by up to lightSamples shadow rays; its rays take nothing of emitters
        LightShare(
            const SceneShader& scene, const Float4& point, const Float4& normal, ASizeT lightSamples, ASizeT rays
        ) noexcept;

        // The rays are the glossy rays of the intersection, which the incident ray found: they weigh the emitters
        // they find against the area lights' emitterSamples shadow rays there
        void weighEmitters(
            const Raytrace& incidentRay, const SceneIntersection& intersection, const Float4& lightCutoff,
            ASizeT emitterSamples, std::optional<SceneShader::LightPointSampler>& emitterSampler
        ) noexcept;

        // The ray's share of the background's radiance: 1 less the shadow rays' weight
        [[nodiscard]] Float backgroundWeight() const noexcept;

        // The ray's share of the radiance of a light's emitter at the point: 0 for the rays that take nothing of
        // emitters and where the point isn't the light's, else the ray's weight against the light's shadow rays (1
        // where they don't sample the point, or don't reach it: beyondShadowRays)
        [[nodiscard]] Float
        emitterWeight(const LightInfo& light, const Float4& point, bool beyondShadowRays = false) const noexcept;
    };
}
