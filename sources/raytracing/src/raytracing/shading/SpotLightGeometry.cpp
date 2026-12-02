#include "raytracing/shading/SpotLightGeometry.h"
#include "../../stdafx.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // the smallest cosine to the axis the slopes divide by: a direction along the shutter's plane
        constexpr Float MinAxisCosine = 1e-12f;

        // The smallest spread of a point emitter's light through a lens (its size at a point per its size at the lens)
        // divided by: at the emitter's real image the light gathers in a point, which this keeps finite
        constexpr Float MinSpread = 1e-4f;

        // How far from the shutter's plane a point of the opening may lie, per the luminaire's size (its length and the
        // shutter's half size): the rounding of its object's placement
        constexpr Float OpeningTolerance = 1e-4f;

        // the lanes x and y of a vector: along the sides
        Float4 sideLanes() noexcept
        {
            return Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
        }

        // Whether the coordinates along the tangents (x, y) lie within the outline of the shape and half size, widened
        // by the margin: a disc's radius against their distance from the center, a rectangle's half sizes against each
        bool withinOutline(const SpotShape shape, const Float4& halfSize, const Float4& coordinates, const Float margin)
        {
            const auto disc = shape == SpotShape::Disc;
            const auto planar = coordinates * sideLanes();
            const auto limits = halfSize + Float4(margin);
            const auto measures = select(disc, dot3v(planar, planar), abs(planar));
            return allTrue(measures <= select(disc, xxxx(limits) * xxxx(limits), limits));
        }

        // The shutter's sides and normal: the spot's tangents and axis turned about u by the first tilt, then about the
        // new v by the second
        void shutterAxes(const SpotLightGeometry& spot, Float4& u, Float4& v, Float4& normal) noexcept
        {
            const auto cosA = xxxx(spot.shutterTilt);
            const auto sinA = yyyy(spot.shutterTilt);
            const auto cosB = zzzz(spot.shutterTilt);
            const auto sinB = wwww(spot.shutterTilt);
            const auto turned = spot.axis * cosA - spot.tangentV * sinA;
            v = multiplyAdd(spot.tangentV, cosA, spot.axis * sinA);
            normal = multiplyAdd(turned, cosB, spot.tangentU * sinB);
            u = spot.tangentU * cosB - turned * sinB;
        }

        // Whether the straight way from a point of the shutter's plane to a point in front of it (both in the shutter's
        // frame) passes the barn doors: through their opening, or between the flaps for a point closer than it
        bool passesBarnDoors(const SpotLightGeometry& spot, const Float4& onShutter, const Float4& point) noexcept
        {
            const auto heights = zzzz(point) - zzzz(onShutter);
            if (!(z(point) > spot.barnDoorDistance))
            {
                return spot.betweenBarnDoors(point);
            }
            const auto crossing =
                multiplyAdd(point - onShutter, (Float4(spot.barnDoorDistance) - zzzz(onShutter)) / heights, onShutter);
            return allTrue(blend<false, false, true, true>(
                abs(crossing) <= spot.barnDoorHalfSize, Zero<Float4>() <= Zero<Float4>()
            ));
        }
    }

    SpotLightGeometry::SpotLightGeometry()
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), emitterShape(SpotShape::Disc),
          emitterHalfSize(Zero<Float4>()), shutterShape(SpotShape::Disc), shutterHalfSize(Float4(0.05f, 0.05f, 0.0f, 0.0f)),
          length(0.1f), honeycombSlope(Zero<Float>()), shutterTilt(Float4(1.0f, 0.0f, 1.0f, 0.0f)),
          lensPower(Zero<Float>()), barnDoorHalfSize(Zero<Float4>()), barnDoorDistance(Zero<Float>())
    {
    }

    Float SpotLightGeometry::emitterArea() const noexcept
    {
        return emitterShape == SpotShape::Disc ? Pi<Float>() * sqr(x(emitterHalfSize))
                                               : Float{4.0f} * x(emitterHalfSize) * y(emitterHalfSize);
    }

    Float SpotLightGeometry::shutterArea() const noexcept
    {
        return shutterShape == SpotShape::Disc ? Pi<Float>() * sqr(x(shutterHalfSize))
                                               : Float{4.0f} * x(shutterHalfSize) * y(shutterHalfSize);
    }

    bool SpotLightGeometry::pointEmitter() const noexcept
    {
        return !(emitterArea() > Zero<Float>());
    }

    bool SpotLightGeometry::tilted() const noexcept
    {
        // the sines (y, w)
        return anyTrue(blend<true, false, true, false>(shutterTilt, Zero<Float4>()) != Zero<Float4>());
    }

    bool SpotLightGeometry::hasLens() const noexcept
    {
        return lensPower != Zero<Float>();
    }

    bool SpotLightGeometry::hasBarnDoors() const noexcept
    {
        return anyTrue(barnDoorHalfSize * sideLanes() > Zero<Float4>());
    }

    bool SpotLightGeometry::extended() const noexcept
    {
        return tilted() || hasLens() || hasBarnDoors();
    }

    Float4 SpotLightGeometry::emitterOffset() const noexcept
    {
        return -axis * length;
    }

    MFloat4x4 SpotLightGeometry::shutterFrame() const noexcept
    {
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        return MFloat4x4(u, v, normal, Zero<Float4>());
    }

    Float4 SpotLightGeometry::shutterNormal() const noexcept
    {
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        return normal;
    }

    Float4 SpotLightGeometry::shutterTangentU() const noexcept
    {
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        return u;
    }

    Float4 SpotLightGeometry::shutterTangentV() const noexcept
    {
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        return v;
    }

    Float SpotLightGeometry::transmission(const Float4& direction) const noexcept
    {
        // the direction along the shutter's sides and normal: its slopes along the sides, the cells' share each
        const auto inFrame = shutterCoordinates(direction);
        const auto cosines = zzzz(inFrame);
        if (!(x(cosines) > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto passed = max(One<Float4>() - Float4(honeycombSlope) * abs(inFrame) / cosines, Zero<Float4>());
        return x(passed * yyyy(passed));
    }

    Float8 SpotLightGeometry::transmission(const Float3x8& directions) const noexcept
    {
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        const auto cosines = dot(directions, convert<Float3>(normal));
        const auto divisors = max(cosines, Float8(MinAxisCosine));
        const auto slopesU = vectorization::abs(dot(directions, convert<Float3>(u))) / divisors;
        const auto slopesV = vectorization::abs(dot(directions, convert<Float3>(v))) / divisors;
        const auto honeycomb = Float8(honeycombSlope);
        const auto passed = max(negativeMultiplyAdd(honeycomb, slopesU, One<Float8>()), Zero<Float8>())
            * max(negativeMultiplyAdd(honeycomb, slopesV, One<Float8>()), Zero<Float8>());
        return select(cosines > Zero<Float8>(), passed, Zero<Float8>());
    }

    Float4 SpotLightGeometry::frameCoordinates(const Float4& offset) const noexcept
    {
        return MFloat4x4(tangentU, tangentV, axis, Zero<Float4>()) * zeroW(offset);
    }

    Float4 SpotLightGeometry::shutterCoordinates(const Float4& offset) const noexcept
    {
        return shutterFrame() * zeroW(offset);
    }

    bool SpotLightGeometry::withinEmitter(const Float4& coordinates) const noexcept
    {
        return withinOutline(emitterShape, emitterHalfSize, coordinates, Zero<Float>());
    }

    bool SpotLightGeometry::withinShutter(const Float4& coordinates, const Float margin) const noexcept
    {
        return withinOutline(shutterShape, shutterHalfSize, coordinates, margin);
    }

    Float4 SpotLightGeometry::barnDoorReach(const Float height) const noexcept
    {
        const auto shutterReach =
            select(shutterShape == SpotShape::Disc, xxxx(shutterHalfSize), shutterHalfSize) * sideLanes();
        const auto distances = Float4(barnDoorDistance);
        const auto shares = clamp(
            Float4(height) / select(distances > Zero<Float4>(), distances, One<Float4>()), Zero<Float4>(),
            One<Float4>()
        );
        return select(
            distances > Zero<Float4>(), multiplyAdd(barnDoorHalfSize * sideLanes() - shutterReach, shares, shutterReach),
            barnDoorHalfSize * sideLanes()
        );
    }

    bool SpotLightGeometry::betweenBarnDoors(const Float4& coordinates) const noexcept
    {
        return allTrue(blend<false, false, true, true>(
            abs(coordinates) <= barnDoorReach(z(coordinates)), Zero<Float4>() <= Zero<Float4>()
        ));
    }

    Float SpotLightGeometry::openingFactor(
        const Float4& fromShutter, const Float4& direction, const Float4& originFromShutter
    ) const noexcept
    {
        const auto frame = shutterFrame();
        const auto heading = frame * zeroW(direction);
        const auto onOpening = frame * zeroW(fromShutter);
        // on the opening, in the shutter's plane (not on a barn door's flap in front of it), from in front of it
        const auto tolerance = OpeningTolerance * (length + max(shutterHalfSize * sideLanes()));
        if (pointEmitter() || !(z(heading) < Zero<Float>()) || vectorization::abs(z(onOpening)) > tolerance)
        {
            return Zero<Float>();
        }
        if (hasBarnDoors() && !passesBarnDoors(*this, onOpening, frame * zeroW(originFromShutter)))
        {
            return Zero<Float>();
        }

        // in the spot's frame: the ray's slopes along the tangents per depth into the hull, bent by the lens towards
        // the axis (by the point's offset from it times the lens's power), on down to the emitter's plane length
        // behind the shutter's center
        const auto at = frameCoordinates(fromShutter);
        const auto inFrame = frameCoordinates(direction);
        const auto cosines = -zzzz(inFrame);
        if (!(x(cosines) > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto slopes = negativeMultiplyAdd(at, Float4(lensPower), inFrame / cosines);
        const auto onEmitter = multiplyAdd(slopes, Float4(length) + zzzz(at), at);
        if (!withinEmitter(onEmitter))
        {
            return Zero<Float>();
        }
        return transmission(-direction);
    }

    SpotLightGeometry::PointEmitterIncidence SpotLightGeometry::pointEmitterIncidence(const Float4& fromShutter) const
        noexcept
    {
        auto incidence = PointEmitterIncidence{Zero<Float4>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        const auto frame = MFloat4x4(u, v, normal, Zero<Float4>());
        const auto at = frame * zeroW(fromShutter);
        const auto heights = zzzz(at);
        if (!(x(heights) > Zero<Float>()) || !(shutterArea() > Zero<Float>()))
        {
            return incidence;
        }

        if (hasLens() && length > Zero<Float>())
        {
            // An untilted shutter, its frame the spot's. The light from the emitter through the lens's point s reaches
            // the height h at s * spread, spread = 1 + h / length - h * lensPower (negative beyond the emitter's real
            // image, where the light crossed): the point gets the light of the lens's point at its offset per spread.
            const auto lengths = Float4(length);
            const auto spreads = One<Float4>() + heights / lengths - heights * Float4(lensPower);
            const auto bounds = select(spreads < Zero<Float4>(), Float4(-MinSpread), Float4(MinSpread));
            const auto bounded = select(abs(spreads) < Float4(MinSpread), bounds, spreads);
            const auto onLens = at / bounded * sideLanes();
            if (!withinShutter(onLens, Zero<Float>()) || (hasBarnDoors() && !passesBarnDoors(*this, onLens, at)))
            {
                return incidence;
            }
            const auto toLens = multiplyAdd(u, xxxx(onLens), v * yyyy(onLens)) - zeroW(fromShutter);
            const auto distances = length3v(toLens);
            incidence.direction = toLens / distances;
            const auto axisCosine = -dot3(incidence.direction, axis);
            if (!(axisCosine > Zero<Float>()))
            {
                return incidence;
            }
            // the flux per area across the axis: the emitter's intensity towards the lens's point, cos_e = length / r,
            // over the solid angle cos_e / r^2 per the lens's area, spread over spread^2 times the area
            const auto emitterDistancesSquared = multiplyAdd(lengths, lengths, dot3v(onLens, onLens));
            const auto fluxes = lengths * lengths
                / (emitterDistancesSquared * emitterDistancesSquared * bounded * bounded);
            incidence.distance = x(distances);
            incidence.shadowDistance = incidence.distance;
            incidence.factor = x(fluxes) / axisCosine * transmission(-incidence.direction);
            return incidence;
        }

        // The line from the emitter through the point: where it crosses the shutter's plane (the share of its way
        // there, from the emitter's height under the plane), through the shutter and the barn doors
        const auto offset = emitterOffset();
        const auto fromEmitter = zeroW(fromShutter) - offset;
        const auto distances = length3v(fromEmitter);
        const auto out = fromEmitter / distances;
        const auto axisCosine = dot3(out, axis);
        if (!(axisCosine > Zero<Float>()))
        {
            return incidence;
        }
        const auto emitterHeights = dot3v(offset, normal);
        const auto shares = -emitterHeights / (heights - emitterHeights);
        const auto crossing = frame * multiplyAdd(fromEmitter, shares, offset);
        if (!withinShutter(crossing, Zero<Float>()) || (hasBarnDoors() && !passesBarnDoors(*this, crossing, at)))
        {
            return incidence;
        }
        incidence.direction = -out;
        incidence.distance = x(distances);
        incidence.shadowDistance = x(distances * (One<Float4>() - shares));
        incidence.factor = axisCosine * transmission(out) / sqr(incidence.distance);
        return incidence;
    }

    Float SpotLightGeometry::pointEmitterFactor(const Float4& fromShutter) const noexcept
    {
        assert(!extended());
        // in front of the shutter, and the shutter open
        const auto fromEmitter = fromShutter - emitterOffset();
        const auto inFrame = frameCoordinates(fromEmitter);
        if (!(z(inFrame) > length) || !(shutterArea() > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // the line from the emitter through the point meets the shutter's plane at length times its slopes
        if (!withinShutter(inFrame * (Float4(length) / zzzz(inFrame)), Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto direction = normalize3(fromEmitter);
        return dot3(direction, axis) * transmission(direction);
    }
}
