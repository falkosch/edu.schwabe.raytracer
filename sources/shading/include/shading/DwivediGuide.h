#pragma once

#include "shading/RandomWalkMedium.h"

namespace shading
{
    using namespace vectorization;

    // Dwivedi's guiding of a random walk through an isotropic scattering medium along an axis (Dwivedi 1982; Krivanek
    // and d'Eon 2014, "A Zero-variance-based Sampling Scheme for Monte Carlo Subsurface Scattering"; Blender's Cycles
    // has it): deep in a medium the light falls off as e^(-x / nu) along the depth x in mean free paths, nu > 1 the
    // diffusion length of the single-scattering albedo. A walk that is to reach a surface along the axis samples by
    // that: the cosine mu of its directions to the axis with the density 1 / ((nu - mu) ln((nu + 1) / (nu - 1))),
    // which prefers the axis, and its distances by the extinction stretched to sigma_t (1 - mu / nu), longer steps
    // along the axis and shorter ones against it. Per wavelength in 8 lanes; a walk samples by one of them
    // (RandomWalk weighs it against the others and against unguided steps).
    struct [[nodiscard]] DwivediGuide
    {
        // the medium's extinction
        Float8 sigmaT;

        // nu, the diffusion lengths in mean free paths (Cycles' fit of their dependence on the albedo), and
        // ln((nu + 1) / (nu - 1))
        Float8 lengths;
        Float8 logs;

        // the wavelengths that scatter, as a mask
        Float8::VectorBoolType scattering;

        // medium: an isotropic one (RandomWalkMedium::reduced)
        explicit DwivediGuide(const RandomWalkMedium& medium) noexcept;

        // The cosine to the axis of a direction for xi in [0, 1), by the wavelength of the lane
        [[nodiscard]] Float sampleCosine(ASizeT lane, Float xi) const noexcept;

        // The extinction that the distances along a direction of the cosine are sampled by, at the lane's wavelength
        [[nodiscard]] Float extinction(ASizeT lane, Float cosine) const noexcept;

        // Per wavelength the density of a step guided along the axis: of its direction per solid angle, by the cosine
        // to the axis, times that of its end, a scattering at the distance (per length) or the medium's boundary
        // there first
        Float8 density(Float cosine, Float distance, bool scatters) const noexcept;

        // The slowest rate among the scattering wavelengths at which light falls off with the depth, sigma_t / nu
        // (infinite where none scatters): the light through a part of a thickness is about e^(-rate thickness)
        [[nodiscard]] Float slowestDecay() const noexcept;
    };
}
