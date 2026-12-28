#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The chord between two unit directions (about their angle) from which light has been bent, 0.02: about a degree
    [[nodiscard]] Float leastBend() noexcept;

    // Whether a transmissive object bends the light that enters it at a point of the one smoothed outer normal and
    // leaves it at a point of the other: a prism of a small angle A turns light by about |eta - 1| A, parallel faces (a
    // pane, a thin wall) not at all. refractionEta as the object gives it (RefractionIndices::refractionEta). Light
    // that isn't bent is the lights' along straight shadow rays, light that is the photons' (CausticMap): the shadow
    // rays, the photons and the rays ask the same
    [[nodiscard]] bool
    bendsLight(const Float4& entryNormal, const Float4& exitNormal, const Float4& refractionEta) noexcept;
}
