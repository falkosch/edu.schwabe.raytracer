#pragma once

#include "BackgroundModel.h"
#include "CompiledSky.h"

#include <raytracing/shading/fog/WispNoise.h>

#include <functional>
#include <memory>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // The noise of a seed, for the bodies' surfaces (half a millisecond to make: who asks keeps it)
    using SurfaceNoises = std::function<std::shared_ptr<const raytracer::WispNoise>(UInt_32)>;

    // How many lights a sky has: its suns, moons and planets of a brightness above 0; under air one at least, a dark
    // one else. 0 for the other backgrounds
    [[nodiscard]] ASizeT skyLightCount(const BackgroundModel& background) noexcept;

    // The sky's suns, moons and planets where they stand at its place and time (celestialPlaces). The suns are
    // blackbodies; they light the moons and planets, those around the planet by what it reflects too (earthshine). What
    // stands nearer hides what is farther: a sun gives less light while a moon, a planet or another sun stands before
    // it, and so do they to each other: a moon in the planet's shadow gets what the planet's air bends there
    [[nodiscard]] CompiledSky compileSky(const BackgroundModel& background, const SurfaceNoises& noises);

    // Its suns alone, as far as nothing hides them, the first of its lights: for their course over a day
    [[nodiscard]] std::vector<raytracer::sky::SkyLight>
    compileSuns(const BackgroundModel& background, const SurfaceNoises& noises);
}
