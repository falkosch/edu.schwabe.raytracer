#pragma once

#include "CausticMap.h"

#include <functional>
#include <memory>
#include <span>

namespace raytracer
{
    using namespace vectorization;

    struct RaytraceConfiguration;
    struct SpectralContext;
    struct StatisticsCookie;

    // The caustics of the configuration's scene by its causticPhotons photons, of the contexts' wavelengths in turn;
    // null for a scene without an object that casts them, or where a cancelled() that turned true stopped it. In two
    // rounds: the first finds which casters and lights bring the light (CausticPairs), the second sends the rest there.
    // The same for any number of threads. eye, pixelAngle: as CausticMap takes them. Not in a parallel region
    [[nodiscard]] std::unique_ptr<CausticMap> traceCaustics(
        const RaytraceConfiguration& configuration, std::span<const SpectralContext> contexts, const Float4& eye,
        Float pixelAngle, const std::function<bool()>& cancelled, StatisticsCookie& statistics
    );
}
