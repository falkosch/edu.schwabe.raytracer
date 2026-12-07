#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // The scattering medium of a random walk for subsurface scattering, per wavelength in 8 lanes: the extinction
    // sigma_t = 1 / mean free path and the scattering sigma_s = alpha sigma_t, the single-scattering albedo alpha
    // such that all the orders of scattering together reflect the albedo the surface shows (van de Hulst's inversion
    // with the anisotropy by the similarity relation, as Cycles takes it: d'Eon, "A Hitchhiker's Guide to Multiple
    // Scattering", equation 53.7). A walk alternates distances sampled by one wavelength's extinction, picked by the
    // throughput, and scatterings; the other wavelengths ride along, weighed by their own extinction per the mean
    // density over the picks (single-sample multiple importance sampling over the wavelengths).
    struct [[nodiscard]] RandomWalkMedium
    {
        // a walk's bounces before the medium switches to its isotropic equivalent (reduced(); Cycles' level), before
        // its first Russian roulette (the next ones after four times as many each: half of the walks go on, twice as
        // heavy; of the walks in a white half-space one in sqrt(n) is left after n bounces, so every round costs as
        // many steps as the walks up to the first), and before it is given up (six rounds)
        static constexpr ASizeT SimilarityBounces = 9;
        static constexpr ASizeT RouletteBounces = 1024;
        static constexpr ASizeT MaxBounces = RouletteBounces << 12;

        Float8 sigmaT;
        Float8 sigmaS;

        // a walk's throughput at its start: 1, less where a dark albedo's alpha is raised to MinAlpha (a phase
        // function of nearly no scattering makes endless walks; Cycles' remedy)
        Float8 entryThroughput;

        // Henyey and Greenstein's g
        Float anisotropy;

        // albedo: what the surface reflects of the light that enters, in [0, 1]; meanFreePaths: in scene units, 0 for
        // a wavelength that doesn't scatter (it reflects nothing)
        RandomWalkMedium(const Float8& albedo, const Float8& meanFreePaths, Float anisotropy) noexcept;

        // The isotropic medium that scatters alike after many bounces (the similarity relation): sigma_s (1 - g), the
        // absorption kept; an isotropic medium itself
        RandomWalkMedium reduced() const noexcept;

        // Whether any wavelength scatters
        [[nodiscard]] bool scatters() const noexcept;

        // The wavelength a step is sampled by: the lane picked with xiLane by the throughput times alpha, and the
        // wavelengths' shares of the picks (lanePicks, summing to 1). Float8::SIZE where nothing is left to pick.
        [[nodiscard]] ASizeT pickLane(const Float8& throughput, Float xiLane, Float8& lanePicks) const noexcept;

        // The distance to the walk's next scattering, by the extinction of a wavelength picked with xiLane by the
        // throughput times alpha, and the wavelengths' shares of the picks (lanePicks, summing to 1). Infinite where
        // nothing is left to pick.
        [[nodiscard]] Float
        sampleDistance(const Float8& throughput, Float xiLane, Float xiDistance, Float8& lanePicks) const noexcept;

        // The factor on the throughput of a step that scatters at the distance, or reaches the medium's boundary
        // there first: sigma_s e^(-sigma_t d), or e^(-sigma_t d), per their densities' mean over the picks
        Float8 scatteringWeight(Float distance, const Float8& lanePicks) const noexcept;
        Float8 boundaryWeight(Float distance, const Float8& lanePicks) const noexcept;
    };
}
