#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  // forward declaration
  class SceneShader;

  /*
   * Struct for the fixed raytrace parameters.
   */
  struct RaytraceBaseParameters {
    // parameters used within raytracing
    Float visibilityCutoff;
    Float maxDistance;
    ASizeT maxTraceDepth;
    SceneShader *sceneShader;
    Int cullingOrientation;

    // Distribution ray tracing: the most reflection rays of a glossy surface per hit, and the most shadow rays to an
    // area light (a sphere or box light) per intersection. Fewer are traced the less they add to the pixel. 0 is
    // Whitted ray tracing: one mirror ray (rough surfaces keep their highlights), one shadow ray to the area light's
    // nearest point (hard shadows).
    ASizeT glossySamples;
    ASizeT areaLightRays;

    // The most shadow rays to an area light at a thermal camera's hits, whose temperature takes the warmth of the light
    // they absorb: areaLightRays, which the raytracer moves here for such a render (heat itself has no lights)
    ASizeT warmingLightRays;

    // The shadow rays to an area light after which a hit takes no more where they agree: all reached the light
    // (wholly seen) or none did (wholly hidden). For sphere, box, disc, tube and form lights and spots without gobo,
    // honeycomb and mirrored hull (whose points light by their irradiance alone), not for the environment, and only
    // where the hit takes no highlight from the light (whose BRDF differs by the point). Penumbrae keep all
    // areaLightRays; a shadow that these first rays all miss is lost at that hit. 0 is off: every hit takes all its
    // rays. For previews: a third fewer shadow rays for little more noise.
    ASizeT areaLightFirstRays;

    // Diffuse interreflection (one bounce): the most rays a diffuse hit gathers the light of other surfaces with,
    // fewer the less it adds to the pixel. They replace the ambient light at that hit; their own hits keep it. 0 is
    // off: the ambient light stands in for the interreflection everywhere.
    ASizeT diffuseSamples;

    // Subsurface scattering: the most points around a hit on a scattering surface (SurfaceShading::subsurface) at
    // which it gathers the light that enters (Raytracer::traceSubsurface), in fours, fewer the less its diffusion adds
    // to the pixel. 0 is off: such a surface reflects as Lambert's with its diffusion, as it does where it adds less
    // than one of the samples would and at the hits of diffuse rays.
    ASizeT subsurfaceSamples;

    // Dispersion: the most rays a mirror refraction of a dispersive dielectric splits into where its wavelengths spread
    // apart by more than a pixel (Raytracer::traceDispersedTransmission: groups of neighbouring wavelengths, each
    // refracted by its mean index), at most one per wavelength of a context (8). 1 (or 0) refracts them all along one
    // ray by their mean index, their Fresnel reflectances still their own: no rainbow, one ray per refraction.
    ASizeT dispersionRays;

    // Fog (SceneShader::setFog): the most samples of the lights' light that it scatters towards a ray, each a point of
    // the ray and a shadow ray, fewer the less the ray adds to the pixel (scatterInFog). 0 is the fastest: an estimate
    // of each light's light, without shadows, gobos' patterns or noise. Without fog it has no effect.
    ASizeT fogSamples;

    // A lens (RaytraceParameters::lens): the most primary rays that a pixel takes where what it shows is out of focus,
    // one per two pixels of its blur's diameter, in previews and full renders alike (too few leave a blurred
    // background as noise, in the denoiser's guides too). The sub-samples (superSamplingFactor) are the anti-aliasing:
    // a pixel takes one primary ray for each of them at least, and those of its blur in whole rounds over them, each
    // ray through another point of the lens. 0 is the fastest: the image is the pinhole's, everything sharp.
    ASizeT dofPrimaryRays;

    // Caustics (CausticMap): how many photons the scene's lights send at the objects that bend or mirror their light
    // (glass, smooth metals and coats), before the image is rendered. Where they land on a diffuse surface, their
    // density is the light that glass focuses and mirrors throw there: the shadow rays then take no light through
    // glass that bends it (a ball, a lens; a pane's stays theirs), and the diffuse rays none of an emitter that they
    // find through glass or a mirror. Kept between frames as the irradiance records are. 0 is off: shadow rays pass all
    // glass straight, and mirrors light what only diffuse rays find.
    ASizeT causticPhotons;

    // Many-light sampling at the hits of diffuse rays (and further along their paths): the most point lights (and
    // sphere lights without shadow rays) whose shadow rays such a hit traces. With more lights, it picks that many by
    // their unshadowed diffuse light, unbiased (SceneShader::sampleLighting). 0 takes every light.
    ASizeT manyLightSamples;

    // A thermal camera's further bounces of heat: the most rays in a row that the hits of a diffuse ray's path send on,
    // each as often as its hit reflects and sends back heat (Raytracer::traceHeatBounce). 0 is one bounce, as light
    // has: what those hits reflect is the air's. More show what surfaces of low emissivity pass on, for more rays
    // (thermal previews of the Cornell box: 1.2 times the time with 1, 1.65 with all). Other sensors ignore it.
    ASizeT heatBounces;

    // Picks the sample pattern of the distribution ray tracing: 0 is the default, other values render the same image
    // with other samples (e.g. to measure its noise). Whitted ray tracing doesn't sample and ignores it.
    UInt_32 seedOffset;

    // The most radiance one glossy reflection ray or diffuse ray adds: a brighter one is scaled down to it, keeping its
    // colour. It keeps single rays that find a small, bright spot (a light through a mirror or glass) from dominating
    // their pixel ("fireflies"), but biases: very bright glossy reflections and interreflections get darker
    // (raytracerui's 4 darkens caustics and glossy reflections of lights by up to 6 percentage points more than
    // unclamped). 0 is off.
    Float glossyClamp;

    // After a glossy reflection or a diffuse ray, the mirror reflections further along the path, also behind glass,
    // don't show the emissive objects of area lights either (Raytrace::glossy carries on). It removes the glitter of
    // glossy -> mirror -> light paths and the speckles of diffuse -> mirror -> light paths (caustics), but biases:
    // the light along them goes missing. (Through glass alone the emitters are the shadow rays' without it:
    // Raytrace::lightShare.)
    bool regularizePaths;

    // Logs how busy the threads were in each pass of a render (PassLoad: a "Pass ..." line per pass), for checking
    // the CPU load of a change
    bool logPassLoad;

    // Adaptive sampling: after every pixel's first round of sub-samples, a pixel whose neighbours' sub-samples spread
    // so much that the standard error of a mean of theirs exceeds adaptiveThreshold takes further rounds, as many as
    // bring that error below it (k rounds divide it by sqrt(k + 1)), up to adaptiveRounds; each on the grid shifted
    // within its cells and at hero wavelengths shifted within their strata. The neighbours judge a pixel, not its own
    // sub-samples: those would bias it (AdaptiveRounds). The spread is that of the sub-samples' luminance in display
    // values (y / (1 + y), encoded with the exponent 1 / 2.2), so 1/255 is about one step of an 8-bit image.
    // 0 rounds is off; a pixel needs 2 x 2 sub-samples at least, and Whitted ray tracing (no glossy, area light and
    // diffuse samples) doesn't sample adaptively.
    ASizeT adaptiveRounds;
    Float adaptiveThreshold;

    // Denoises the image once rendered (ATrousDenoiser), guided by the normal, depth and diffuse albedo of each pixel's
    // first hit that isn't a smooth mirror or glass (PixelFeatures). It blurs noise within surfaces, not across their
    // edges, but biases: fine detail of the lighting (sharp shadows and highlights, reflected detail) blurs too.
    // Whitted ray tracing doesn't sample and isn't denoised.
    bool denoise;

    // Irradiance caching (IrradianceCache, Ward et al. 1988): before the pixels, records of the irradiance that
    // diffuse rays gather, 16 times diffuseSamples rays each (at least 256, each limited to 64 times their mean), at
    // primary hits on grids of 32 down to 4 pixels where the records don't cover them fully yet, per sub-sample of the
    // first round (each has its own wavelengths); their radii clamped by their neighbours'. Diffuse hits the records
    // cover fully take their irradiance instead of tracing diffuse rays, partly covered ones blend it with their rays'
    // by the coverage; the others and the further rounds of adaptive sampling trace them. Interpolation errors are
    // smooth; rare bright paths (caustics through mirrors and glass, highlights) are left to the hits' own rays.
    bool irradianceCaching;

    // Filters the textures and the environment over what each ray stands for (RayCone, HDRImage::sampleFiltered): the
    // pixel's sub-sample, carried on by mirrors and glass, or a sample's share of a lobe. Off (the default), they are
    // sampled at the ray's point: minified textures alias, and the noise of the rays that find them is theirs.
    bool textureFiltering;

    RaytraceBaseParameters() noexcept;
  };
}
