#pragma once

#include "RaytraceOutput.h"
#include "RaytraceParameters.h"

namespace raytracer {
  using namespace vectorization;

  /*
   * Struct for the bundled raytrace configuration.
   */
  struct RaytraceConfiguration : RaytraceParameters, RaytraceOutput {
    ASizeT runId;

    RaytraceConfiguration() noexcept;

    RaytraceConfiguration &operator=(const RaytraceParameters &parameters) noexcept {
      this->visibilityCutoff = parameters.visibilityCutoff;
      this->maxDistance = parameters.maxDistance;
      this->maxTraceDepth = parameters.maxTraceDepth;
      this->sceneShader = parameters.sceneShader;
      this->cullingOrientation = parameters.cullingOrientation;
      this->glossySamples = parameters.glossySamples;
      this->areaLightRays = parameters.areaLightRays;
      this->warmingLightRays = parameters.warmingLightRays;
      this->areaLightFirstRays = parameters.areaLightFirstRays;
      this->diffuseSamples = parameters.diffuseSamples;
      this->subsurfaceSamples = parameters.subsurfaceSamples;
      this->dispersionRays = parameters.dispersionRays;
      this->fogSamples = parameters.fogSamples;
      this->causticPhotons = parameters.causticPhotons;
      this->manyLightSamples = parameters.manyLightSamples;
      this->heatBounces = parameters.heatBounces;
      this->seedOffset = parameters.seedOffset;
      this->glossyClamp = parameters.glossyClamp;
      this->regularizePaths = parameters.regularizePaths;
      this->logPassLoad = parameters.logPassLoad;
      this->adaptiveRounds = parameters.adaptiveRounds;
      this->adaptiveThreshold = parameters.adaptiveThreshold;
      this->denoise = parameters.denoise;
      this->irradianceCaching = parameters.irradianceCaching;
      this->textureFiltering = parameters.textureFiltering;

      this->resolution = parameters.resolution;
      this->perspectiveZPlanes = parameters.perspectiveZPlanes;
      this->perspectiveFOV = parameters.perspectiveFOV;
      this->samplingFactor = parameters.samplingFactor;
      this->superSamplingFactor = parameters.superSamplingFactor;
      this->tileSize = parameters.tileSize;
      this->cancellable = parameters.cancellable;
      this->centerFirst = parameters.centerFirst;
      this->keepIrradianceRecords = parameters.keepIrradianceRecords;
      this->spectralOutput = parameters.spectralOutput;
      this->rawMaps = parameters.rawMaps;
      this->sensor = parameters.sensor;
      this->observer = parameters.observer;
      this->camera = parameters.camera;

      return *this;
    }
  };
}
