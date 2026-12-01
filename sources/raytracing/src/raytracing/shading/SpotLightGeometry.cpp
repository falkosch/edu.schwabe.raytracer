#include "raytracing/shading/SpotLightGeometry.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // the smallest cosine to the axis the slopes divide by: a direction along the shutter's plane
        constexpr Float MinAxisCosine = 1e-12f;

        // Whether the coordinates along the tangents (x, y) lie within the outline of the shape and half size, widened
        // by the margin: a disc's radius against their distance from the center, a rectangle's half sizes against each
        bool withinOutline(const SpotShape shape, const Float4& halfSize, const Float4& coordinates, const Float margin)
        {
            const auto disc = shape == SpotShape::Disc;
            const auto planar = coordinates * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto limits = halfSize + Float4(margin);
            const auto measures = select(disc, dot3v(planar, planar), abs(planar));
            return allTrue(measures <= select(disc, xxxx(limits) * xxxx(limits), limits));
        }
    }

    SpotLightGeometry::SpotLightGeometry()
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), emitterShape(SpotShape::Disc),
          emitterHalfSize(Zero<Float4>()), shutterShape(SpotShape::Disc), shutterHalfSize(Float4(0.05f, 0.05f, 0.0f, 0.0f)),
          length(0.1f), honeycombSlope(Zero<Float>())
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

    Float4 SpotLightGeometry::emitterOffset() const noexcept
    {
        return -axis * length;
    }

    Float SpotLightGeometry::transmission(const Float4& direction) const noexcept
    {
        const auto cosine = dot3(direction, axis);
        if (!(cosine > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto slopeU = vectorization::abs(dot3(direction, tangentU)) / cosine;
        const auto slopeV = vectorization::abs(dot3(direction, tangentV)) / cosine;
        return max(One<Float>() - honeycombSlope * slopeU, Zero<Float>())
            * max(One<Float>() - honeycombSlope * slopeV, Zero<Float>());
    }

    Float8 SpotLightGeometry::transmission(const Float3x8& directions) const noexcept
    {
        const auto cosines = dot(directions, convert<Float3>(axis));
        const auto divisors = max(cosines, Float8(MinAxisCosine));
        const auto slopesU = vectorization::abs(dot(directions, convert<Float3>(tangentU))) / divisors;
        const auto slopesV = vectorization::abs(dot(directions, convert<Float3>(tangentV))) / divisors;
        const auto honeycomb = Float8(honeycombSlope);
        const auto passed = max(negativeMultiplyAdd(honeycomb, slopesU, One<Float8>()), Zero<Float8>())
            * max(negativeMultiplyAdd(honeycomb, slopesV, One<Float8>()), Zero<Float8>());
        return select(cosines > Zero<Float8>(), passed, Zero<Float8>());
    }

    Float4 SpotLightGeometry::frameCoordinates(const Float4& offset) const noexcept
    {
        return MFloat4x4(tangentU, tangentV, axis, Zero<Float4>()) * zeroW(offset);
    }

    bool SpotLightGeometry::withinEmitter(const Float4& coordinates) const noexcept
    {
        return withinOutline(emitterShape, emitterHalfSize, coordinates, Zero<Float>());
    }

    bool SpotLightGeometry::withinShutter(const Float4& coordinates, const Float margin) const noexcept
    {
        return withinOutline(shutterShape, shutterHalfSize, coordinates, margin);
    }

    Float SpotLightGeometry::openingFactor(const Float4& fromShutter, const Float4& direction) const noexcept
    {
        const auto cosines = -dot3v(direction, axis);
        if (pointEmitter() || !(x(cosines) > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // on into the hull, down to the emitter's plane length behind the shutter's: the point there relative to the
        // emitter's center
        const auto depths = dot3v(fromShutter, axis) + Float4(length);
        const auto onEmitter = multiplyAdd(direction, depths / cosines, fromShutter) - emitterOffset();
        if (!withinEmitter(frameCoordinates(onEmitter)))
        {
            return Zero<Float>();
        }
        return transmission(-direction);
    }

    Float SpotLightGeometry::pointEmitterFactor(const Float4& fromShutter) const noexcept
    {
        // in front of the shutter
        const auto height = dot3(fromShutter, axis);
        if (!(height > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // the line from the emitter through the point meets the shutter's plane at length times its slopes
        const auto fromEmitter = fromShutter - emitterOffset();
        const auto axial = height + length;
        const auto crossingU = length * dot3(fromEmitter, tangentU) / axial;
        const auto crossingV = length * dot3(fromEmitter, tangentV) / axial;
        const auto halfU = x(shutterHalfSize);
        const auto halfV = y(shutterHalfSize);
        const auto passes = shutterShape == SpotShape::Disc
                                ? halfU > Zero<Float>() && sqr(crossingU) + sqr(crossingV) <= sqr(halfU)
                                : halfU > Zero<Float>() && halfV > Zero<Float>()
                                    && vectorization::abs(crossingU) <= halfU && vectorization::abs(crossingV) <= halfV;
        if (!passes)
        {
            return Zero<Float>();
        }
        const auto direction = fromEmitter / length3(fromEmitter);
        return dot3(direction, axis) * transmission(direction);
    }
}
