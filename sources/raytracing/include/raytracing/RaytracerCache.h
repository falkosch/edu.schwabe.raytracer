#pragma once

#include "RaytraceConfiguration.h"

#include "shading/PerLightShadowCache.h"
#include "shading/fog/FogCache.h"

namespace raytracer {
  struct Daylight;
  class IrradianceCache;
  struct IrradianceRecord;
  struct SpectralContext;

  namespace spectral {
    struct Spectrum;
  }

  // per worker thread cached raytracing information
  struct RaytracerCache {
    RaytraceConfiguration configuration;
    StatisticsCookie statistics;
    PerLightShadowCache::ShadowCacheType shadowCache;

    // what the fog keeps between the rays (scatterInFog)
    FogCache fog;

    // The irradiance cache whose records diffuse hits interpolate (RaytraceBaseParameters::irradianceCaching), and
    // while it's filled, where the primary ray of a record leaves it (radius 0 where records cover its hit already)
    const IrradianceCache *irradianceCache;
    IrradianceRecord *recording;
    // where the cache separates its contexts (IrradianceCache::separatesContexts): where the record leaves its
    // irradiance at each context of its set
    spectral::Spectrum *recordingContexts;

    // At whose wavelengths the denoiser's guides take the surfaces' albedos (one for all pixels, whose own wavelengths
    // vary in previews), as the frame's sensor sees them; nullptr for the observer, who sees their RGB
    const SpectralContext *albedoContext;

    // The angle of a pixel at the image's centre (radians, the field of view's tangent per row): a dispersive
    // refraction whose wavelengths spread further apart splits them (Raytracer::traceDispersedTransmission)
    Float dispersionThreshold;

    // While the light of a past time is looked for that warmed a surface (Raytracer::absorbedLight), that time's sky
    // and sun, which the rays find in place of the background; nullptr else
    const Daylight *daylight{};

    explicit RaytracerCache(const RaytraceConfiguration &configuration);

    // Forgets the lights' last occluders: at the start of each tile (or chunk of irradiance records), so that it
    // traces the same way whichever thread takes it, and the counters don't depend on the threads
    void resetShadowCache() noexcept;
  };
}
