#pragma once

#include "CausticNet.h"
#include "WavePatches.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class SceneShader;
    class WavyForm;

    // The nets of light (CausticNet) of a scene's lamps in all of its water with waves. The raytracer sets them up
    // before a frame's rays, which find them in their context (SpectralContext::causticNets)
    class CausticNets final
    {
    public:
        // Of the scene as it is now, null where it has no such water. previous: those of the frame before, whose tiles
        // of the water and the lamps that are still the same it takes over (unless they have become many)
        [[nodiscard]] static std::unique_ptr<CausticNets>
        of(const SceneShader& scene, std::unique_ptr<CausticNets> previous);

        // Whether a hit's form (FacetIntersection::node) is water whose waves gather the light
        [[nodiscard]] bool has(const void* form) const noexcept;

        // The light of a lamp at a point in water of that form per that through still water (CausticNet::at). 1 for a
        // light without a net: the sky's comes from everywhere
        [[nodiscard]] Float
        at(const void* form, ASizeT lightIndex, const Float4& point, Float width) const noexcept;

        // How many patches of waves and tiles of light they have made so far
        [[nodiscard]] ASizeT patchCount() const noexcept;
        [[nodiscard]] ASizeT tileCount() const noexcept;

    private:
        struct Water
        {
            // as a hit names it
            const void* form;
            std::shared_ptr<WavePatches> patches;
            // by the scene's lights: null for one that has none
            std::vector<std::shared_ptr<CausticNet>> nets;
        };

        [[nodiscard]] const Water* find(const void* form) const noexcept;

        // in the order of their forms' addresses
        std::vector<Water> waters;
    };
}
