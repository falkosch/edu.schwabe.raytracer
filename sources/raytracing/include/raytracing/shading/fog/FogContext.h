#pragma once

#include "FogLight.h"
#include "FogLightLanes.h"

#include "../spectral/spectrum.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class EnvironmentPortals;
    class Fog;
    struct SpectralContext;
    struct UnsampledFogLights;

    // What the fog of a scene needs of a spectral context, once per frame and context (SpectralContext::fog): the
    // volumes' albedos at its wavelengths and the lights as the samples are picked by them. Empty without fog.
    struct FogContext
    {
        // each volume's share of scattered light, within [0, 1], and its mean over the reference's wavelengths
        std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>> albedos;
        std::vector<Float> meanAlbedos;

        // the lights that aren't dark, and the environment where it lights the scene
        FogLightLanes lights;

        // the glowing objects that are no lights (SceneShader::getGlows), whose indices follow the environment's, and
        // their emitted spectra, in the scene's order
        FogLightLanes glows;
        std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>> glowEmittance;

        // the ambient light at the reference's wavelengths, summed over them
        Float ambientBrightness{};

        FogContext() noexcept = default;

        // For the fog and the scene's lights, whose emittance the context has. reference: a context of the scene, the
        // same for all of a frame's, its tents as wide as they get, so that they hold every lamp's lines (it may have
        // no lights: it is asked for their spectra). What a pixel's light is expected to be (FogScattering::expected)
        // goes by it, alike at any wavelengths.
        // environmentFluence: the luminance of the environment's radiance over all directions, 0 without one;
        // portals: the environment's (they outlive the context); unsampled: the lights for the fog without samples,
        // null for one with samples. Those without a beam come first then (FogLightLanes::estimatedCount)
        FogContext(
            const Fog& fog, const SpectralContext& context, const SpectralContext& reference,
            const std::vector<std::unique_ptr<LightInfo>>& sceneLights,
            const std::vector<std::shared_ptr<const LightInfo>>& sceneGlows, Float environmentFluence,
            const EnvironmentPortals& portals, const UnsampledFogLights* unsampled
        );
    };
}
