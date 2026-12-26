#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // The light that one of a scene's lights sends to a point in the air, without shadows, by one point of the light: a
    // sample of its fluence (the radiance over all directions, no cosine, as there is no surface) per its emittance.
    // Up to 8 points of the light are weighed by what they bring and one of them picked by it (resampled importance
    // sampling, Talbot et al. 2005): the factor is the mean of all of them, so that only the picked one's shadow ray
    // is noisy.
    struct LightFluence
    {
        // the unit direction to the point of the light, and the distance to where the shadow ray ends, just before the
        // light (a spot's at its shutter); infinite for a directional light
        Float4 direction;
        Float distance{};

        // the fluence per the light's emittance; 0 where the light doesn't reach the point
        Float factor{};

        // the colour of a gobo or an image (each channel's factor; the peak channel's is in factor already), where
        // colored
        Float4 color;
        bool colored{};

        // the bounces off a spot's mirrored hull, whose reflectance to them isn't in factor
        ASizeT bounces{};

        // The fluence at the point by 8 points of the light for the sample variables in [0, 1) (xiPick picks a facet of
        // a mesh light's tree) and the one among them that pick, in [0, 1), says. traced: that of a spot's traced
        // bounces off its mirrored hull instead of its direct light (FogLight::traced)
        [[nodiscard]] static LightFluence sample(
            const LightInfo& light, bool traced, const Float4& point, const Float8& xiX, const Float8& xiY,
            const Float8& xiPick, Float pick
        ) noexcept;
    };
}
