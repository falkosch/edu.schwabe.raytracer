#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct SpotLightGeometry;

    // 8 ways from a point through the opening of a spot light's mirrored hull, traced back through the hull to the
    // emitter (one per lane): what a Monte Carlo estimate over the opening of the light of the hull's bounces needs
    struct SpotHullWays
    {
        // the points of the opening relative to the point, the unit directions there, their squared distances and their
        // cosines to the opening's normal and to the point's
        Float3x8 toPoints;
        Float3x8 directions;
        Float8 distancesSquared;
        Float8 openingCosines;
        Float8 NoLs;

        // the bounces to the emitter; the transmission along the way (honeycomb, barn doors, the gobo's peak channel)
        // and the gobo's colour per that (SpotLightGeometry::GoboTransmissions)
        Float8 bounces;
        Float8 transmissions;
        Float3x8 goboColors;

        // a bit per lane that brings light: it meets the emitter after at least the fewest bounces asked for, from
        // above the point's horizon and in front of the opening
        UInt_32 hits;

        // The ways from a point (fromShutter: relative to the shutter's center) with the normal N through the points of
        // the opening for xi in [0, 1)^2, uniform over it, with at least minBounces up to
        // SpotLightGeometry::MaxTracedBounces (the spot has a hull)
        [[nodiscard]] static SpotHullWays trace(
            const SpotLightGeometry& spot, const Float4& fromShutter, const Float4& N, const Float8& xiX,
            const Float8& xiY, ASizeT minBounces
        ) noexcept;
    };
}
