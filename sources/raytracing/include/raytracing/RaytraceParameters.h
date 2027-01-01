#pragma once

#include "shading/RaytraceBaseParameters.h"

#include "scene/Camera.h"

#include "RaytraceObserver.h"
#include "ThinLens.h"

#include <memory>

namespace raytracer {
  using namespace vectorization;

  namespace spectral {
    class SensorResponse;
  }

  /*
   * Struct for the fixed raytrace parameters.
   */
  struct RaytraceParameters : RaytraceBaseParameters {
    Size2 resolution;

    // x is near-z-plane, y is far-z-plane
    Float2 perspectiveZPlanes;

    Float perspectiveFOV;

    Float samplingFactor;

    // Sets the anti-aliasing ray count
    // is 0 == "1x1 sampling"
    // is 1 == "2x2 sampling"
    // is 2 == "3x3 sampling"
    // ...
    ASizeT superSamplingFactor;

    // The image is rendered in square tiles of this many pixels per side (at least 1), whatever the super-sampling:
    // each tile goes to the next free thread
    ASizeT tileSize;

    // A newer request (Raytracer::trigger) stops this render at its next tile or irradiance record: its image is
    // then never finished and the observer doesn't get it. Without it, the render finishes and the observer gets
    // it, also when a newer request waits (RaytraceOutput::state then tells that it is stale)
    bool cancellable;

    // A render that has taken longer than this (seconds) is stopped by a newer request as a cancellable one is, also
    // where it isn't one: a render that was expected to be quick and isn't. Its photons (causticPhotons) are then
    // stopped even where centerFirst would have it render its first tiles. 0, the default: never
    Float_64 cancellableAfter;

    // A cancellable render that follows a stopped one renders the first quarter of its tiles (the middle of the
    // image) before a newer request can stop it: of requests in a row (a camera key held), every render shows that
    // much
    bool centerFirst;

    // The scene is as it was at the request before this one, only the camera may have moved: the render keeps the
    // irradiance records of the render before it and traces records only where the new view isn't covered by them
    // (Raytracer::traceIrradianceRecords). Its image then isn't the one a render from scratch gives: for previews
    bool keepIrradianceRecords;

    // The render also keeps the spectra of its pixels (RaytraceOutput::spectralImage): the mean of each of the 8
    // wavelengths of its sub-samples, each in a bin of its own. Off by default: it costs a store per sub-sample and
    // the denoiser's filtering of 8 more channels (the UI keeps it on, for its spectral display mode)
    bool spectralOutput;

    // The timing and depth maps stay as the render measured them (RaytraceOutput::timingMap, depthMap), not scaled to
    // [0, 1] per channel (HDRImage::normalizeEachChannel): whoever shows one scales it. Off by default (the UI sets
    // it: a frame's two maps take 0.3 ms to scale, and it rarely shows one)
    bool rawMaps;

    // What sees the scene in the place of the human observer (spectral::builtInSensor): the render samples its
    // wavelengths, and the image holds its signal in the display-linear colours it shows its channels in (one channel:
    // a grey). None by default: the observer
    std::shared_ptr<const spectral::SensorResponse> sensor;

    // The lens the camera sees the scene through; none by default: a pinhole, everything sharp
    ThinLens lens;

    RaytraceObserver *observer;

    Camera *camera;

    RaytraceParameters() noexcept;
  };
}
