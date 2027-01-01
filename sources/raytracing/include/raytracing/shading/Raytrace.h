#pragma once

#include "../geometry/SceneIntersection.h"
#include "RayCone.h"

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class RayMedia;
    struct LightShare;
    struct PixelFeatures;
    struct PrimaryFog;
    struct SpectralContext;

    /**
   * Adds visibility properties to a RayCast
   */
    struct Raytrace
    {
        RayCast rayCast;

        const SceneIntersection* originIntersection;

        ASizeT traceDepth;

        // The ray's share of the pixel: the sample budgets at its hit (glossy rays, area light rays) shrink with it
        Float visibilityIndex;

        // The share of the pixel that rides on the ray's estimate: the visibility index, but not divided among the rays
        // a glossy reflection splits into, since each of them estimates the whole reflection. The cutoffs of dim rays
        // and lights read it, so that they don't depend on the number of glossy rays.
        Float importance;

        // Spectral data of the path's hero wavelength, shared by every ray of the path
        const SpectralContext* spectralContext;

        // Seeds the sampling along the ray (glossy reflections), derived from the pixel and its sub-sample
        UInt_32 seed;

        // The sample sequence at the ray's hit and the ray's block in it (sampling.h, stratifiedIndex): a pixel's
        // primary rays share one sequence and take one block each, so that its sub-samples spread their samples
        // jointly. Secondary rays sample on their own: their seed, block 0.
        UInt_32 strataSeed;
        UInt_32 stratum;

        // A glossy reflection or diffuse ray: the emissive objects of area lights don't show in it
        // (ObjectShader::isLightEmitter)
        bool glossy;

        // The path bounced off a diffuse surface already (a diffuse ray, or a ray further along its path): its hits
        // trace no diffuse rays of their own (one bounce of interreflection) and keep the ambient light
        bool diffuseBounce;

        // How many further bounces of heat lie behind the ray (RaytraceBaseParameters::heatBounces): 0 for a diffuse
        // ray, one more for each ray that a hit along its path sent on
        UInt_32 heatBounce;

        // A diffuse ray, or a ray that smooth mirrors and glass sent on from one: the light of an emitter that it finds
        // through an object that casts caustics is the photons' (SpectralContext::caustics). A reflection off a rough
        // surface from outside ends it: that surface has the light by its highlight, which no photon brings
        bool causticPath;

        // Whether glass has bent the ray's way since it left its hit (bendsLight; lightShare, and only with photons):
        // the hit's shadow rays don't take the light of the emitters it finds
        bool bent;

        // A glossy ray whose reflection weighs the area lights it finds against their shadow rays (multiple importance
        // sampling): an emitter it hits returns its light (IlluminatedIntersection::emitterLight)
        bool weighsEmitters;

        // Where a primary ray's path leaves the denoiser's guides (RaytraceBaseParameters::denoise): its hit, or the
        // hit a smooth mirror or glass reflects or refracts; nullptr for other rays
        PixelFeatures* features;

        // Where a primary ray of a denoised frame leaves the light that the fog on its way scatters, and the dither of
        // its samples; nullptr for other rays, which return that light as theirs
        PrimaryFog* fog;

        // Where a primary ray leaves the pass index of the object it hits (ObjectGeometry::getPassIndex): the pixel's in
        // the pass index map (RaytraceOutput::passIndexMap), for one of its sub-samples; nullptr for other rays
        UInt_32* passIndex;

        // The wavelengths whose light the ray carries, as bits of the spectral context's lanes (lane k bit k, a run of
        // neighbouring lanes): all, or a group of a dispersive refraction's (Raytracer::traceDispersedTransmission),
        // which refracts on with its own indices; the ray's estimate of the other lanes is discarded
        UInt_32 lanes;

        // What the ray keeps of the background and of the area lights' emitters it finds: a diffuse or glossy ray's
        // hit takes that light by shadow rays too, and so do the rays that carry such a ray on through transmissive
        // surfaces (its refractions, not its reflections: the shadow rays pass those surfaces straight). nullptr for
        // other rays: all of it.
        const LightShare* lightShare;

        // The transmissive objects the ray is inside of (glass within glass), nullptr in air and for a ray that doesn't
        // cull faces. Its ids are the ray cast's (RayCast::insideIds): set both by inMedia or within
        const RayMedia* media;

        // How wide the ray is, for the filtering of the textures and the background it finds
        // (RaytraceBaseParameters::textureFiltering); without extent they are sampled at its point
        RayCone cone;

        // Every lane of a context
        static constexpr UInt_32 AllLanes = 0xffu;

        Raytrace() noexcept;

        explicit Raytrace(
            const RayCast& rayCast, const SceneIntersection* originIntersection, ASizeT traceDepth,
            Float visibilityIndex,
            const SpectralContext* spectralContext, UInt_32 seed = Zero<UInt_32>()
        ) noexcept;

        // The ray is inside the media's objects (nullptr or none: in air)
        void inMedia(const RayMedia* inside) noexcept;

        // The ray stays in what the incident ray is in: one that its hit reflects, or sends on with its culling
        void within(const Raytrace& incident) noexcept;
    };
}
