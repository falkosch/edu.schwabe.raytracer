#pragma once

#include "shading/DwivediGuide.h"
#include "shading/RandomWalkMedium.h"

namespace shading
{
    using namespace vectorization;

    // One random walk through a scattering medium, from where it enters to where it leaves: step by step a direction
    // and a distance (step()), which its owner follows through the object and answers with what ended the step
    // (scatter(), or cross() for a surface before the distance). The wavelengths share the walk: each step is sampled
    // by one of them, picked by the throughput, the others weighed against it (RandomWalkMedium).
    //
    // In an isotropic medium (the medium's own or, after RandomWalkMedium::SimilarityBounces, its reduced one) a
    // walk's steps are guided along the axis, the surface's normal where the walk entered (DwivediGuide): a share of
    // its scatterings picks the direction and the distance by Dwivedi's densities, the others as the medium has them.
    // A near walk is guided back towards the surface it came through, which it leaves the sooner (walks in a nearly
    // white medium take thousands of steps otherwise); a far walk is guided into the depth, towards the surface on the
    // other side: the light through an object, which unguided walks reach only once in e^(depth / diffusion length)
    // times. The walks of a hit are of both kinds, by fixed shares, and weigh each other by multiple importance
    // sampling over the whole walks (the balance heuristic: a walk's throughput is its value per the mean of both
    // kinds' densities of it, each the product of its steps' densities), so that they add up as walks of one kind do.
    class RandomWalk
    {
    public:
        enum class Kind
        {
            // every step as the medium has it
            Unguided,
            // guided towards the surface the walk entered through
            Near,
            // guided towards the opposite surface
            Far
        };

        // a walk whose throughput falls below this at every wavelength is given up
        static constexpr auto Cutoff = static_cast<Float>(1e-4);

        // the shares of the scatterings of a near and a far walk that are guided
        static constexpr auto NearGuidedShare = static_cast<Float>(0.5);
        static constexpr auto FarGuidedShare = static_cast<Float>(0.95);

        // medium, similar (medium.reduced()) and guide (of similar) must outlive the walk. axis: the unit normal out
        // of the surface the walk enters through. direction: the walk's first, into the medium. farShare: the share of
        // the hit's walks that are Far (the others Near; ignored by an unguided walk, whose fellows are all unguided).
        // seed: the walk's own.
        RandomWalk(
            const RandomWalkMedium& medium, const RandomWalkMedium& similar, const DwivediGuide& guide,
            const Float4& axis, const Float4& direction, Kind kind, Float farShare, UInt_32 seed
        ) noexcept;

        // The walk's next step: the direction it goes on in and the distance to its next scattering. false when the
        // walk is given up: nothing left of it, lost to the roulette (RandomWalkMedium::RouletteBounces; the walks it
        // spares carry the others' part), or after RandomWalkMedium::MaxBounces steps.
        bool step(Float4& direction, Float& distance) noexcept;

        // The step ended at its distance: the walk scatters there
        void scatter() noexcept;

        // The step met a surface after the distance, before its own: the walk leaves there, or goes on behind it in
        // the same medium (the next step keeps the direction)
        void cross(Float distance) noexcept;

        // What the walk carries per wavelength, weighed against the other kind
        Float8 throughput() const noexcept;

    private:
        enum class Sampling
        {
            // direction and distance as the medium has them
            Medium,
            // both from the mix of the medium's and the guide's
            Guided
        };

        const RandomWalkMedium& medium;
        const RandomWalkMedium& similar;
        const DwivediGuide& guide;
        Float4 axis;
        Float4 direction;
        Kind kind;
        // the kinds' shares of the hit's walks: this walk's and the other's
        Float ownShare;
        Float otherShare;
        UInt_32 seed;
        ASizeT bounce;
        // the bounce of the next roulette
        ASizeT roulette;
        // the walk's value per its own kind's density, and the other kind's density per its own
        Float8 carried;
        Float densityRatio;
        // of the step under way
        Float8 picks;
        Float distance;
        Sampling sampling{Sampling::Medium};
        bool turns{false};

        [[nodiscard]] const RandomWalkMedium& mediumAt() const noexcept;

        // the factor of a step that ended after the distance by a scattering or at a surface
        void weigh(Float ended, bool scatters) noexcept;
    };
}
