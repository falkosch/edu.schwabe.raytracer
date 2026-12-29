#pragma once

#include "CausticLight.h"
#include "CausticPhotonTree.h"

namespace raytracer
{
    using namespace vectorization;

    // The light that a scene's glass and mirrors throw on its diffuse surfaces (caustics), as photons traced from the
    // lights (Jensen 1996), before a render's passes. It is the light of the paths light - glass or mirrors - diffuse
    // surface alone: what reaches a surface straight, also through glass that doesn't bend it (bendsLight), stays the
    // shadow rays', and what comes from other surfaces the diffuse rays'.
    class CausticMap
    {
    public:
        // eye, pixelAngle: the camera's position and the angle between its pixels' rays, below which no detail shows.
        // probe, cancelled: as CausticPhotonTree takes them. Not in a parallel region
        CausticMap(
            const CausticPhotonTree::Photons& photons, const Float4& eye, Float pixelAngle,
            const CausticPhotonTree::Probe& probe, Float wavelengthStep = spectral::DELTA_LAMBDA,
            const CausticPhotonTree::Cancelled& cancelled = CausticPhotonTree::never
        );

        // The light on the point of a surface with the unit normal, at the context's wavelengths. coarse: by an eighth
        // of the photons, for the hits of diffuse rays, of which many add up
        [[nodiscard]] CausticLight
        lightAt(const SpectralContext& context, const Float4& point, const Float4& normal, bool coarse) const noexcept;

        // how many photons landed
        [[nodiscard]] ASizeT size() const noexcept;

    private:
        ASizeT photonCount;
        CausticPhotonTree fine;
        CausticPhotonTree coarse;
    };
}
