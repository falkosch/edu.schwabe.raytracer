#include "raytracing/shading/SpotLightGeometry.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpotGobo.h"
#include "raytracing/shading/SpotHull.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // the smallest cosine to the axis the slopes divide by: a direction along the shutter's plane
        constexpr auto MinAxisCosine = static_cast<Float>(1e-12);

        // The smallest spread of a point emitter's light through a lens (its size at a point per its size at the lens)
        // divided by: at the emitter's real image the light gathers in a point, which this keeps finite
        constexpr auto MinSpread = static_cast<Float>(1e-4);

        // How far from the shutter's plane a point of the opening may lie, per the luminaire's size (its length and the
        // shutter's half size): the rounding of its object's placement
        constexpr auto OpeningTolerance = static_cast<Float>(1e-4);

        // the lanes x and y of a vector: along the sides
        Float4 sideLanes() noexcept
        {
            return Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
        }

        // Whether the coordinates along the tangents (x, y) lie within the outline of the shape and half size, widened
        // by the margin: a disc's radius against their distance from the center, a rectangle's half sizes against each
        [[nodiscard]] bool withinOutline(
            const SpotShape shape, const Float4& halfSize, const Float4& coordinates, const Float margin
        ) noexcept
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

        // A gobo's transmission without one: 1
        [[nodiscard]] SpotLightGeometry::GoboTransmissions noGobo() noexcept
        {
            return {One<Float8>(), Float3x8(One<Float8>(), One<Float8>(), One<Float8>())};
        }

        // The gobo's transmission at 8 points of its plane (along its sides from its center): the image's where they
        // fall in the bounding square of the plane's outline, turned, 0 beyond it. The coordinates come in lanes; the
        // image's texels one lane after the other (a gather).
        [[nodiscard]] SpotLightGeometry::GoboTransmissions goboLanes(
            const SpotLightGeometry& spot, const Float8& u, const Float8& v
        ) noexcept
        {
            const auto gate = spot.goboPlane == SpotGoboPlane::Gate;
            const auto shape = gate ? spot.emitterShape : spot.shutterShape;
            const auto halfSize = gate ? spot.emitterHalfSize : spot.shutterHalfSize;
            const auto reach = max(select(shape == SpotShape::Disc, xxxx(halfSize), halfSize) * sideLanes());
            // a point emitter's gate is its center
            const auto perSpan = reach > Zero<Float>() ? Half<Float>() / reach : Zero<Float>();
            const auto cosine = Float8(x(spot.goboTurn) * perSpan);
            const auto sine = Float8(y(spot.goboTurn) * perSpan);
            const auto texU = multiplyAdd(u, cosine, multiplyAdd(v, sine, Half<Float8>()));
            const auto texV = negativeMultiplyAdd(u, sine, multiplyAdd(v, cosine, Half<Float8>()));
            const auto inside =
                (texU >= Zero<Float8>()) & (texU <= One<Float8>()) & (texV >= Zero<Float8>()) & (texV <= One<Float8>());
            alignas(YMM_ALIGNMENT) Float lanesU[Float8::SIZE];
            alignas(YMM_ALIGNMENT) Float lanesV[Float8::SIZE];
            store(clamp(texU, Zero<Float8>(), One<Float8>()), lanesU);
            store(clamp(texV, Zero<Float8>(), One<Float8>()), lanesV);
            const auto& image = spot.gobo->getImage();
            Float3 texels[Float8::SIZE];
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                texels[lane] = convert<Float3>(image.sampleBilinear(
                    Float4(lanesU[lane], lanesV[lane], Zero<Float>(), Zero<Float>()), TextureWrap::Clamp
                ));
            }
            const Float3x8 channels(texels);
            const auto transmission = [&inside](const Float8& channel)
            {
                return select(inside, clamp(channel, Zero<Float8>(), One<Float8>()), Zero<Float8>());
            };
            const auto red = transmission(channels.soaX);
            if (!spot.gobo->isColored())
            {
                return {red, noGobo().colors};
            }
            const auto green = transmission(channels.soaY);
            const auto blue = transmission(channels.soaZ);
            const auto peaks = max(red, max(green, blue));
            const auto passes = peaks > Zero<Float8>();
            const auto divisors = select(passes, peaks, One<Float8>());
            return {
                peaks,
                Float3x8(
                    select(passes, red / divisors, One<Float8>()), select(passes, green / divisors, One<Float8>()),
                    select(passes, blue / divisors, One<Float8>())
                )
            };
        }

        // The colour of a gobo's transmission without one
        Float4 noGoboColor() noexcept
        {
            return Float4(One<Float>(), One<Float>(), One<Float>(), Zero<Float>());
        }

        // The first lane's
        [[nodiscard]] SpotLightGeometry::GoboTransmission firstLane(
            const SpotLightGeometry::GoboTransmissions& transmissions
        ) noexcept
        {
            alignas(YMM_ALIGNMENT) Float peaks[Float8::SIZE];
            Float3 colors[Float3x8::SIZE_SOA];
            store(transmissions.peaks, peaks);
            store(transmissions.colors, colors);
            return {peaks[0], convert<Float4>(colors[0])};
        }

        // Whether the straight way from a point of the shutter's plane to a point in front of it (both in the shutter's
        // frame) passes the barn doors: through their opening, or between the flaps for a point closer than it
        [[nodiscard]] bool
        passesBarnDoors(const SpotLightGeometry& spot, const Float4& onShutter, const Float4& point) noexcept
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

    SpotLightGeometry::SpotLightGeometry() noexcept
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), emitterHalfSize(Zero<Float4>()),
          shutterHalfSize(Float4(static_cast<Float>(0.05), static_cast<Float>(0.05), Zero<Float>(), Zero<Float>())),
          emitterShape(SpotShape::Disc), shutterShape(SpotShape::Disc), gobo(nullptr), goboPlane(SpotGoboPlane::Gate),
          goboTurn(OneX<Float4>()), shutterTilt(Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>())),
          barnDoorHalfSize(Zero<Float4>()), barnDoorDistance(Zero<Float>()), length(static_cast<Float>(0.1)),
          honeycombSlope(Zero<Float>()), lensPower(Zero<Float>()), gel(zeroW(One<Float4>())),
          hullReflectance(Zero<Float4>())
    {
    }

    Float SpotLightGeometry::emitterArea() const noexcept
    {
        return emitterShape == SpotShape::Disc ? Pi<Float>() * sqr(x(emitterHalfSize))
                                               : static_cast<Float>(4) * x(emitterHalfSize) * y(emitterHalfSize);
    }

    Float SpotLightGeometry::shutterArea() const noexcept
    {
        return shutterShape == SpotShape::Disc ? Pi<Float>() * sqr(x(shutterHalfSize))
                                               : static_cast<Float>(4) * x(shutterHalfSize) * y(shutterHalfSize);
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

    bool SpotLightGeometry::hasGel() const noexcept
    {
        return anyTrue3(gel != One<Float4>());
    }

    bool SpotLightGeometry::hasGobo() const noexcept
    {
        return gobo != nullptr;
    }

    bool SpotLightGeometry::hasColoredGobo() const noexcept
    {
        return gobo && gobo->isColored();
    }

    bool SpotLightGeometry::hasReflector() const noexcept
    {
        return hull != nullptr;
    }

    bool SpotLightGeometry::mirrorImages() const noexcept
    {
        return hasReflector() && emitterShape == SpotShape::Rectangle && shutterShape == SpotShape::Rectangle
            && !tilted() && !hasLens();
    }

    ASizeT SpotLightGeometry::untracedBounces() const noexcept
    {
        return mirrorImages() ? MaxImageBounces : Zero<ASizeT>();
    }

    void SpotLightGeometry::buildHull(const Float4& reflectance)
    {
        hullReflectance = max(zeroW(reflectance), Zero<Float4>());
        hull = anyTrue3(hullReflectance > Zero<Float4>()) && !pointEmitter() && length > Zero<Float>()
                   ? std::make_shared<const SpotHull>(*this)
                   : nullptr;
    }

    bool SpotLightGeometry::extended() const noexcept
    {
        return tilted() || hasLens() || hasBarnDoors() || hasGobo();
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

    Float8 SpotLightGeometry::barnDoorTransmissions(
        const Float8& u, const Float8& v, const Float4& point
    ) const noexcept
    {
        if (!hasBarnDoors())
        {
            return One<Float8>();
        }
        if (!(z(point) > barnDoorDistance))
        {
            return betweenBarnDoors(point) ? One<Float8>() : Zero<Float8>();
        }
        // where the ways cross the plane of their opening
        const auto shares = Float8(barnDoorDistance / z(point));
        const auto crossingsU = multiplyAdd(Float8(x(point)) - u, shares, u);
        const auto crossingsV = multiplyAdd(Float8(y(point)) - v, shares, v);
        const auto through = (vectorization::abs(crossingsU) <= Float8(x(barnDoorHalfSize)))
            & (vectorization::abs(crossingsV) <= Float8(y(barnDoorHalfSize)));
        return select(through, One<Float8>(), Zero<Float8>());
    }

    Float4 SpotLightGeometry::intoHull(const Float4& onShutter, const Float4& direction) const noexcept
    {
        const auto depths = max(-dot3v(direction, shutterNormal()), Float4(MinAxisCosine));
        return zeroW(negativeMultiplyAdd(onShutter, Float4(lensPower), direction / depths));
    }

    Float3x8 SpotLightGeometry::intoHull(const Float3x8& onShutter, const Float3x8& directions) const noexcept
    {
        const auto depths = max(-dot(directions, convert<Float3>(shutterNormal())), Float8(MinAxisCosine));
        return multiplyAdd(onShutter, Float8(-lensPower), directions / depths);
    }

    SpotLightGeometry::GoboTransmission SpotLightGeometry::goboTransmission(const Float4& coordinates) const noexcept
    {
        return firstLane(goboAt(Float8(x(coordinates)), Float8(y(coordinates))));
    }

    SpotLightGeometry::GoboTransmissions SpotLightGeometry::goboAt(const Float8& u, const Float8& v) const noexcept
    {
        return gobo ? goboLanes(*this, u, v) : noGobo();
    }

    SpotLightGeometry::GoboTransmission SpotLightGeometry::goboAlong(
        const Float4& onShutter, const Float4& direction
    ) const noexcept
    {
        return firstLane(
            gobo ? goboAlong(Float3x8(convert<Float3>(onShutter)), Float3x8(convert<Float3>(direction))) : noGobo()
        );
    }

    SpotLightGeometry::GoboTransmissions SpotLightGeometry::goboAlong(
        const Float3x8& onShutter, const Float3x8& directions
    ) const noexcept
    {
        if (!gobo)
        {
            return noGobo();
        }
        Float4 u, v, normal;
        shutterAxes(*this, u, v, normal);
        if (goboPlane == SpotGoboPlane::Shutter)
        {
            return goboLanes(*this, dot(onShutter, convert<Float3>(u)), dot(onShutter, convert<Float3>(v)));
        }
        // in the spot's frame: the rays' way into the hull, bent by the lens, down to the emitter's plane
        const auto tangentU3 = convert<Float3>(tangentU);
        const auto tangentV3 = convert<Float3>(tangentV);
        const auto axis3 = convert<Float3>(axis);
        const auto into = intoHull(onShutter, directions);
        const auto depths = -dot(into, axis3);
        const auto ways = (Float8(length) + dot(onShutter, axis3)) / max(depths, Float8(MinAxisCosine));
        auto transmissions = goboLanes(
            *this, multiplyAdd(dot(into, tangentU3), ways, dot(onShutter, tangentU3)),
            multiplyAdd(dot(into, tangentV3), ways, dot(onShutter, tangentV3))
        );
        const auto intoTheHull =
            (depths > Zero<Float8>()) & (dot(directions, convert<Float3>(normal)) < Zero<Float8>());
        transmissions.peaks = select(intoTheHull, transmissions.peaks, Zero<Float8>());
        return transmissions;
    }

    SpotLightGeometry::OpeningView SpotLightGeometry::openingView(
        const Float4& fromShutter, const Float4& direction, const Float4& originFromShutter
    ) const noexcept
    {
        const auto black = OpeningView{noGoboColor(), Zero<Float>(), Zero<ASizeT>()};
        const auto frame = shutterFrame();
        const auto heading = frame * zeroW(direction);
        const auto onOpening = frame * zeroW(fromShutter);
        // on the opening, in the shutter's plane (not on a barn door's flap in front of it), from in front of it
        if (const auto tolerance = OpeningTolerance * (length + max(shutterHalfSize * sideLanes()));
            pointEmitter() || !(z(heading) < Zero<Float>()) || vectorization::abs(z(onOpening)) > tolerance)
        {
            return black;
        }
        if (hasBarnDoors() && !passesBarnDoors(*this, onOpening, frame * zeroW(originFromShutter)))
        {
            return black;
        }
        const auto gate = goboPlane == SpotGoboPlane::Gate;
        const auto viewThrough = [&](const Float4& onEmitter, const ASizeT bounces) -> OpeningView
        {
            const auto [peak, color] = goboTransmission(select(gate, onEmitter, onOpening));
            return {color, transmission(-direction) * peak, bounces};
        };

        // in the spot's frame: the ray's way into the hull, bent by the lens, down to the emitter's plane length behind
        // the shutter's center, where it goes that way
        const auto at = frameCoordinates(fromShutter);
        const auto into = frameCoordinates(intoHull(fromShutter, direction));
        if (const auto depths = -zzzz(into); x(depths) > Zero<Float>())
        {
            if (const auto onEmitter = multiplyAdd(into, (Float4(length) + zzzz(at)) / depths, at);
                withinEmitter(onEmitter))
            {
                return viewThrough(onEmitter, Zero<ASizeT>());
            }
        }
        if (!hull)
        {
            return black;
        }

        // the mirrored hull: on from the opening along the bent ray through the bounces
        const auto [hits, bounces, emitterU, emitterV] = hull->trace(
            Float3x8(convert<Float3>(at)), Float3x8(convert<Float3>(normalize3(into))), MaxTracedBounces
        );
        if ((hits & One<UInt_32>()) == Zero<UInt_32>())
        {
            return black;
        }
        alignas(YMM_ALIGNMENT) Float pathBounces[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float pathU[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float pathV[Float8::SIZE];
        store(bounces, pathBounces);
        store(emitterU, pathU);
        store(emitterV, pathV);
        return viewThrough(
            Float4(pathU[0], pathV[0], Zero<Float>(), Zero<Float>()), static_cast<ASizeT>(pathBounces[0])
        );
    }

    SpotLightGeometry::PointEmitterIncidence SpotLightGeometry::pointEmitterIncidence(const Float4& fromShutter) const
        noexcept
    {
        auto incidence =
            PointEmitterIncidence{Zero<Float4>(), Zero<Float>(), Zero<Float>(), Zero<Float>(), noGoboColor()};
        const auto through = [&](const Float4& onShutter, const Float factor)
        {
            // the gobo in the gate: at the point emitter, the emitter's center
            const auto [peak, color] =
                goboTransmission(select(goboPlane == SpotGoboPlane::Gate, Zero<Float4>(), onShutter));
            incidence.factor = factor * peak;
            incidence.goboColor = color;
        };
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
            // The emitter's center in the shutter's frame: c along its sides, d deep behind its plane. The light from
            // it through the lens's point s reaches the height h at s * spread - c h / d, spread = 1 + h / d - h *
            // lensPower (negative beyond the emitter's real image, where the light crossed): the point gets the light
            // of the lens's point that goes to it.
            const auto center = frame * emitterOffset();
            const auto depths = -zzzz(center);
            const auto shares = heights / depths;
            const auto spreads = One<Float4>() + shares - heights * Float4(lensPower);
            const auto bounds = select(spreads < Zero<Float4>(), Float4(-MinSpread), Float4(MinSpread));
            const auto bounded = select(abs(spreads) < Float4(MinSpread), bounds, spreads);
            const auto onLens = multiplyAdd(center, shares, at) / bounded * sideLanes();
            if (!withinShutter(onLens, Zero<Float>()) || (hasBarnDoors() && !passesBarnDoors(*this, onLens, at)))
            {
                return incidence;
            }
            const auto toLens = multiplyAdd(u, xxxx(onLens), v * yyyy(onLens)) - zeroW(fromShutter);
            const auto distances = length3v(toLens);
            incidence.direction = toLens / distances;
            const auto normalCosine = -dot3(incidence.direction, normal);
            if (!(normalCosine > Zero<Float>()))
            {
                return incidence;
            }
            // the flux per area along the lens's plane: the emitter's intensity towards the lens's point, its cosine to
            // the axis (depth along it) / r, over the solid angle (d / r) / r^2 per the lens's area, spread over
            // spread^2 times the area
            const auto fromCenter = onLens - center;
            const auto axisDepths = dot3v(fromCenter, frame * axis);
            const auto emitterDistancesSquared = dot3v(fromCenter, fromCenter);
            const auto fluxes =
                axisDepths * depths / (emitterDistancesSquared * emitterDistancesSquared * bounded * bounded);
            incidence.distance = x(distances);
            incidence.shadowDistance = incidence.distance;
            through(onLens, x(max(fluxes, Zero<Float4>())) / normalCosine * transmission(-incidence.direction));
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
        through(crossing, axisCosine * transmission(out) / sqr(incidence.distance));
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
