#include "raytracing/shading/PhotometricLightGeometry.h"
#include "../../stdafx.h"

#include "raytracing/shading/PhotometricProfile.h"

namespace raytracer
{
    PhotometricLightGeometry::PhotometricLightGeometry() noexcept
        : axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>()), profile(),
          tiltFactor(One<Float>())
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
        alignas(YMM_ALIGNMENT) Float intensities[Float8::SIZE];
        store(profile->intensities(Float8(x(inFrame)), Float8(y(inFrame)), Float8(z(inFrame))), intensities);
        return intensities[0] * tiltFactor;
    }
}
