#include "raytracing/shading/PhotometricLightGeometry.h"
#include "../../stdafx.h"

#include "raytracing/shading/PhotometricProfile.h"

namespace raytracer
{
    PhotometricLightGeometry::PhotometricLightGeometry() noexcept
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), tiltFactor(One<Float>())
    {
    }

    void PhotometricLightGeometry::setProfile(std::shared_ptr<const PhotometricProfile> loaded) noexcept
    {
        profile = std::move(loaded);
        // the angle of the point (along -y, across it)
        const auto down = dot3v(axis, -OneY<Float4>());
        const auto across = sqrt(max(negativeMultiplyAdd(down, down, One<Float4>()), Zero<Float4>()));
        tiltFactor = profile ? profile->tiltFactor(x(atan2(down, across)) * static_cast<Float>(180) / Pi<Float>())
                             : One<Float>();
    }

    Float PhotometricLightGeometry::factor(const Float4& direction) const noexcept
    {
        if (!profile)
        {
            return Zero<Float>();
        }
        // the direction along the axis and across it, in lane 0
        const auto inFrame = MFloat4x4(axis, tangentU, tangentV, Zero<Float4>()) * zeroW(direction);
        return x1(profile->intensities(Float8(x(inFrame)), Float8(y(inFrame)), Float8(z(inFrame)))) * tiltFactor;
    }

    Float8 PhotometricLightGeometry::radianceFactors(const Float3x8& directions) const noexcept
    {
        if (!profile)
        {
            return Zero<Float8>();
        }
        const auto along = dot(directions, convert<Float3>(axis));
        const auto alongU = dot(directions, convert<Float3>(tangentU));
        const auto alongV = dot(directions, convert<Float3>(tangentV));
        const auto shares = profile->intensities(along, alongU, alongV);
        if (solid)
        {
            return shares * Float8(tiltFactor * solid->referenceArea) / solid->projectedAreas(alongU, along, alongV);
        }
        return shares * Float8(tiltFactor)
            / max(vectorization::abs(along), Float8(PhotometricProfile::MinOpeningCosine));
    }

    Float PhotometricLightGeometry::radianceFactor(const Float4& direction) const noexcept
    {
        return x1(radianceFactors(Float3x8(convert<Float3>(direction))));
    }

    Float PhotometricLightGeometry::radianceBound() const noexcept
    {
        if (!profile)
        {
            return Zero<Float>();
        }
        // a solid's: at most the peak intensity where it shows the least area
        return solid ? tiltFactor * solid->referenceArea / solid->leastArea
                     : profile->openingRadianceBound() * tiltFactor;
    }
}
