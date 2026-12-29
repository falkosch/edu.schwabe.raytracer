#pragma once

#include "BackgroundModel.h"
#include "CompiledSky.h"

#include <raytracing/shading/fog/WispNoise.h>

#include <functional>
#include <memory>

namespace scenemodel
{
    using namespace vectorization;

    // The noise of a seed, for the bodies' surfaces (half a millisecond to make: who asks keeps it)
    using SurfaceNoises = std::function<std::shared_ptr<const raytracer::WispNoise>(UInt_32)>;

    // How many lights a sky has: its suns, moons and planets of a brightness above 0; under air one at least, a dark
    // one else. 0 for the other backgrounds
    [[nodiscard]] ASizeT skyLightCount(const BackgroundModel& background) noexcept;

    // The sky's suns, moons and planets where they stand at its place and time (celestialPlaces). The suns are
    // blackbodies; they light the moons and planets, those around the planet by what it reflects too (earthshine), and
    // give less light while one of these stands before them. No sun's light is taken from a moon in the planet's shadow
    [[nodiscard]] CompiledSky compileSky(const BackgroundModel& background, const SurfaceNoises& noises);

    // The first sun's light per the Sun's outside the air (raytracer::sky::SkyLight::perSunlight), whatever hides it
    [[nodiscard]] std::shared_ptr<const raytracer::spectral::TabulatedSpectrum>
    firstSunlight(const BackgroundModel& background);
}
