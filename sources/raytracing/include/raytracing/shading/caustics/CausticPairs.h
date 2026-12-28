#pragma once

#include "CausticCaster.h"
#include "CausticPhoton.h"

#include <span>
#include <vector>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    class SceneShader;
    struct SpectralContext;

    // The objects that cast caustics and the lights whose light they send on, as pairs that photons are sent for: more
    // for those that bring more light. How much a pair brings is first a guess (the light on the caster's box, without
    // shadows), then what the photons sent by that guess found (learn): panes, whose light goes on straight, and
    // casters in the shade get few of the others.
    class CausticPairs
    {
    public:
        struct Pair
        {
            UInt_32 caster;
            UInt_32 light;
            // a spot's light after its mirrored hull's bounces, not its direct one (LightFluence::sample)
            bool traced;
        };

        struct Pick
        {
            ASizeT pair;
            // the pair's share of the picks
            Float probability;
        };

        // The pairs of the scene's finite objects and its lights; the contexts tell how bright these are. Runs on all
        // threads: not in a parallel region
        CausticPairs(const SceneShader& scene, std::span<const SpectralContext> contexts);

        // Whether no light reaches any object that casts caustics
        [[nodiscard]] bool empty() const noexcept;

        // Whether any object of the scene casts caustics
        [[nodiscard]] bool hasCasters() const noexcept;

        [[nodiscard]] const Pair& operator[](ASizeT index) const noexcept;
        [[nodiscard]] const CausticCaster& casterOf(const Pair& pair) const noexcept;

        // The pair at the place in [0, 1) of all of them side by side, each as wide as its share
        [[nodiscard]] Pick pick(Float place) const noexcept;

        // Ends the first round of picks, `sent` of them, which these photons came of, and starts the second, of `next`:
        // each pair's share is then what evens out the flux of the photons that land
        void learn(std::span<const CausticPhoton> landed, ASizeT sent, ASizeT next);

        // How many picks the pair got in all rounds, on average: 1 per this is the weight of each of its photons
        [[nodiscard]] Float expectedPicks(ASizeT pair) const noexcept;

        // Without a second round: all picks are the first one's
        void finish(ASizeT sent) noexcept;

    private:
        std::vector<CausticCaster, AlignedAllocator<CausticCaster>> casters;
        std::vector<Pair> pairs;
        // each light's luminance, about
        std::vector<Float> brightness;
        // the shares of the running round, the sums of those before each pair, and the picks expected of the rounds
        // that ended or are set
        std::vector<Float> shares;
        std::vector<Float> sums;
        std::vector<Float> picks;

        void setShares(std::vector<Float> weights);
    };
}
