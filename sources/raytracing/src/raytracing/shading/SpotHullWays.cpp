#include "raytracing/shading/SpotHullWays.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpotHull.h"
#include "raytracing/shading/SpotLightGeometry.h"

#include <cassert>

namespace raytracer
{
    SpotHullWays SpotHullWays::trace(
        const SpotLightGeometry& spot, const Float4& fromShutter, const Float4& N, const Float8& xiX, const Float8& xiY,
        const ASizeT minBounces
    ) noexcept
    {
        assert(spot.hull);
        // the opening's points: a disc's by the square root of the radius, a rectangle's evenly
        const auto disc = spot.shutterShape == SpotShape::Disc;
        const auto halfU = Float8(x(spot.shutterHalfSize));
        const auto halfV = Float8(y(spot.shutterHalfSize));
        auto onU = (xiX * Two<Float8>() - One<Float8>()) * halfU;
        auto onV = (xiY * Two<Float8>() - One<Float8>()) * halfV;
        // a branch for the light's own shape: a rectangle takes no sine and root
        if (disc)
        {
            Float8 sines, cosines;
            sincos(xiY * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            const auto radii = vectorization::sqrt(xiX) * halfU;
            onU = radii * cosines;
            onV = radii * sines;
        }
        const auto onShutter = multiplyAdd(
            Float3x8(convert<Float3>(spot.shutterTangentU())), onU,
            Float3x8(convert<Float3>(spot.shutterTangentV())) * onV
        );
        SpotHullWays ways;
        ways.toPoints = onShutter - Float3x8(convert<Float3>(zeroW(fromShutter)));
        ways.distancesSquared = dot(ways.toPoints, ways.toPoints);
        ways.directions = ways.toPoints / vectorization::sqrt(ways.distancesSquared);
        ways.openingCosines = -dot(ways.directions, convert<Float3>(spot.shutterNormal()));
        ways.NoLs = dot(ways.directions, convert<Float3>(N));

        // past the barn doors (their opening seen from the point), on into the hull in the spot's frame, bent by the
        // lens, through its bounces
        const auto tangentU3 = convert<Float3>(spot.tangentU);
        const auto tangentV3 = convert<Float3>(spot.tangentV);
        const auto axis3 = convert<Float3>(spot.axis);
        const auto into = spot.intoHull(onShutter, ways.directions);
        const auto [pathHits, pathBounces, emitterU, emitterV] = spot.hull->trace(
            Float3x8(dot(onShutter, tangentU3), dot(onShutter, tangentV3), dot(onShutter, axis3)),
            normalize(Float3x8(dot(into, tangentU3), dot(into, tangentV3), dot(into, axis3))),
            SpotLightGeometry::MaxTracedBounces
        );
        ways.bounces = pathBounces;
        // the gobo where the paths meet its plane: the gate where they meet the emitter
        const auto gate = spot.goboPlane == SpotGoboPlane::Gate;
        const auto [peaks, colors] = spot.goboAt(select(gate, emitterU, onU), select(gate, emitterV, onV));
        ways.transmissions = spot.transmission(-ways.directions) * peaks
            * spot.barnDoorTransmissions(onU, onV, spot.shutterCoordinates(fromShutter));
        ways.goboColors = colors;
        const auto counted = (ways.NoLs > Zero<Float8>()) & (ways.openingCosines > Zero<Float8>())
            & (pathBounces >= Float8(static_cast<Float>(minBounces))) & (ways.transmissions > Zero<Float8>());
        ways.hits = pathHits & static_cast<UInt_32>(isNegative(counted));
        return ways;
    }
}
