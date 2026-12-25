#include "raytracing/shading/RayCone.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The least cosine of a ray to a surface: a footprint seen nearly edge-on is longer than any lookup covers
        constexpr auto MinCosine = static_cast<Float>(1e-3);
    }

    RayCone::RayCone() noexcept : width(), spread(), samplesPerSolidAngle()
    {
    }

    RayCone::RayCone(const Float widthIn, const Float spreadIn) noexcept
        : width(widthIn), spread(spreadIn), samplesPerSolidAngle()
    {
    }

    bool RayCone::hasExtent() const noexcept
    {
        return width != Zero<Float>() || spread != Zero<Float>();
    }

    Float RayCone::angle() const noexcept
    {
        if (!(samplesPerSolidAngle > Zero<Float>()))
        {
            return spread;
        }
        // a cone of the solid angle that one sample takes is 2 sqrt(it / pi) wide
        constexpr auto Four = static_cast<Float>(4);
        const auto share =
            min(Four * ReciprocalPi<Float>() / samplesPerSolidAngle, MaxLobeSpread * MaxLobeSpread);
        return vectorization::sqrt(multiplyAdd(spread, spread, share));
    }

    RayCone RayCone::after(const Float distance) const noexcept
    {
        const auto grows = angle();
        const auto there = width + grows * distance;
        return there < Zero<Float>() ? RayCone(-there, -grows) : RayCone(there, grows);
    }

    RayCone RayCone::reflected(const Float curvature, const Float cosine) const noexcept
    {
        // over the footprint, which is width / cosine long, the normal turns by the curvature and the reflected
        // direction by twice as much
        return {width, spread + Two<Float>() * curvature * width / max(cosine, MinCosine)};
    }

    RayCone RayCone::refracted(
        const Float eta, const Float curvature, const Float cosine, const Float refractedCosine
    ) const noexcept
    {
        // the refracted direction is eta d - (cos t - eta cos i) n (n towards the ray's side): its derivative over the
        // footprint, without the change of the cosines
        return {
            width,
            eta * spread - (refractedCosine - eta * cosine) * curvature * width / max(cosine, MinCosine)
        };
    }

    RayCone RayCone::withLobeShare(const ASizeT samples, const Float density) const noexcept
    {
        auto cone = *this;
        // no density at all counts as a sample of the widest spread
        cone.samplesPerSolidAngle = hasExtent()
                                        ? max(static_cast<Float>(samples) * density, static_cast<Float>(1e-6))
                                        : Zero<Float>();
        return cone;
    }

    Float4 RayCone::footprint(
        const Float4& direction, const Float4& normal, const SurfaceDifferentials& differentials
    ) const noexcept
    {
        // The cone cuts the surface in an ellipse: as wide as the cone across the plane of the ray and the normal,
        // per the cosine longer in it. The first axis is the direction's part along the surface; straight onto it, any
        // direction along it does, as one across the normal and an axis that isn't close to it
        const auto cosine = dot3v(direction, normal);
        const auto along = zeroW(direction - cosine * normal);
        const auto sine = length3v(along);
        const auto upright = x(abs(normal)) < Half<Float>() ? OneX<Float4>() : OneY<Float4>();
        const auto first = x(sine) < MinCosine ? normalize3(cross3(normal, upright)) : along / sine;
        const auto second = cross3(normal, first);
        const auto diameter = Float4(width);
        const auto longer = diameter / max(abs(cosine), Float4(MinCosine));

        // how much u and v change along the two diameters: (u1, v1, u2, v2)
        const auto& uGradient = differentials.uGradient;
        const auto& vGradient = differentials.vGradient;
        const auto ofFirst = xy_xy(dot3v(uGradient, first), dot3v(vGradient, first));
        const auto ofSecond = xy_xy(dot3v(uGradient, second), dot3v(vGradient, second));
        return xz_xz(ofFirst, ofSecond) * xy_xy(longer, diameter);
    }
}
