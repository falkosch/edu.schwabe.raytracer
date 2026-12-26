#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // The reflectance of a dielectric interface under a thin film (a soap bubble's skin, oil on water, a lens's
    // coating) for unpolarized light, 8 cosines and wavelengths at once: the light that the film's two sides reflect
    // interferes, over all its passes through the film (Airy's sum). The film absorbs nothing: what isn't reflected is
    // transmitted, and the reflectance is the same from both sides (the cosines are those of one ray's two directions).
    // negNdotI, etaItoT and etaTtoI are as fresnelReflectance takes them, I and T being the media on the film's two
    // sides. filmRatioSquared is the square of the film's index per I's; phases, one per lane, are 4 pi times the
    // film's thickness times I's index per the wavelength (in vacuum): times the ratio and the cosine inside the film
    // they are the phase between the two sides' light. A phase of 0, or a film of an index that one of the media has,
    // gives fresnelReflectance. 1 where T can't take the light; where only the film can't (its index is below both
    // media's, an air gap), the light tunnels through a thin one.
    [[nodiscard]] Float8 filmReflectance(
        const Float8& negNdotI, const Float8& etaItoT, const Float8& etaTtoI, const Float8& filmRatioSquared,
        const Float8& phases
    ) noexcept;
}
