#include "raytracing/shading/SphereLightCap.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/tangent_frame.h"

namespace raytracer
{
    SphereLightCap::SphereLightCap(const LightInfo& light, const Float4& point) noexcept
        : origin(point), center(light.position), radius(light.radius)
    {
        const auto toCenter = light.position - point;
        centerDistance = length3(toCenter);
        w = toCenter / centerDistance;
        const auto frame = tangentFrame(w);
        u = frame.row0;
        v = frame.row1;
        visibleCap = vectorization::sqrt(max(Zero<Float>(), One<Float>() - sqr(light.radius / centerDistance)));
    }

    Float4 SphereLightCap::samplePoint(const Float4& xi) const noexcept
    {
        // the basis as the rows of a matrix: v * frame takes v out of it (as in brdf::sampleGGXNormal)
        const auto frame = MFloat4x4(u, v, w, Zero<Float4>());

        // a point of the cap's disk (r cos phi, r sin phi), lifted onto the unit sphere towards the point (-w)
        Float4 sinPhi, cosPhi;
        sincos(yyyy(xi) * (Two<Float4>() * Pi<Float4>()), sinPhi, cosPhi);
        const auto r = vectorization::sqrt(xxxx(xi)) * Float4(visibleCap);
        const auto disk = r * blend<false, true, false, false>(cosPhi, sinPhi);
        const auto lift = vectorization::sqrt(max(Zero<Float4>(), negativeMultiplyAdd(r, r, One<Float4>())));
        const auto onUnitSphere = blend<false, false, true, true>(disk, zeroW(-lift)) * frame;
        return multiplyAdd(onUnitSphere, Float4(radius), center) - origin;
    }

    Float3x8 SphereLightCap::samplePoints(const Float8& xiX, const Float8& xiY) const noexcept
    {
        const auto frame = MFloat4x4(u, v, w, Zero<Float4>());

        Float8 sinPhi, cosPhi;
        sincos(xiY * (Two<Float8>() * Pi<Float8>()), sinPhi, cosPhi);
        const auto r = vectorization::sqrt(xiX) * Float8(visibleCap);
        const auto lift = vectorization::sqrt(max(Zero<Float8>(), negativeMultiplyAdd(r, r, One<Float8>())));
        const auto onUnitSphere = Float3x8(r * cosPhi, r * sinPhi, -lift) * frame;
        return multiplyAdd(onUnitSphere, Float8(radius), Float3x8(convert<Float3>(center)))
            - Float3x8(convert<Float3>(origin));
    }

    Float4 SphereLightCap::centerPoint() const noexcept
    {
        return center - w * radius - origin;
    }

    Float SphereLightCap::solidAnglePdf(const Float4& toPoint) const noexcept
    {
        // the density on the disk, per area of the sphere: the disk is the cap's projection, scaled by the lift (the
        // cosine between the sphere's normal and the direction to the point's center)
        const auto normal = (origin + toPoint - center) / radius;
        const auto lift = -dot3(normal, w);
        if (!(visibleCap > Zero<Float>()) || !(lift > Zero<Float>()))
        {
            return Zero<Float>();
        }
        const auto areaPdf = lift / (Pi<Float>() * sqr(visibleCap * radius));

        // per solid angle: the distance squared over the cosine at the sphere, which goes to 0 at the cap's rim
        const auto distanceSquared = dot3(toPoint, toPoint);
        const auto distance = vectorization::sqrt(distanceSquared);
        const auto cosine = max(-dot3(normal, toPoint) / distance, static_cast<Float>(1e-4));
        return areaPdf * distanceSquared / cosine;
    }

    Float8 SphereLightCap::solidAnglePdf(const Float3x8& toPoints) const noexcept
    {
        if (!(visibleCap > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        // the density on the disk per area of the sphere, then per solid angle, as for one point
        const auto normal =
            (Float3x8(convert<Float3>(origin)) + toPoints - Float3x8(convert<Float3>(center))) / Float8(radius);
        const auto lift = -dot(normal, convert<Float3>(w));
        const auto areaPdf = lift / Float8(Pi<Float>() * sqr(visibleCap * radius));
        const auto distanceSquared = dot(toPoints, toPoints);
        const auto cosine =
            max(-dot(normal, toPoints) / vectorization::sqrt(distanceSquared), Float8(static_cast<Float>(1e-4)));
        return select(lift > Zero<Float8>(), areaPdf * distanceSquared / cosine, Zero<Float8>());
    }
}
