#include "raytracing/shading/PhotometricLightGeometry.h"
#include "../../stdafx.h"

#include "raytracing/shading/PhotometricProfile.h"

namespace raytracer
{
    PhotometricLightGeometry::PhotometricLightGeometry()
        : profile(), axis(-OneY<Float4>()), tangentU(OneX<Float4>()), tangentV(OneZ<Float4>())
    {
    }

    Float PhotometricLightGeometry::factor(const Float4& direction) const noexcept
    {
        if (!profile)
        {
            return Zero<Float>();
        }
        // the direction along the axis and the C planes, in lane 0
        const auto inFrame = MFloat4x4(axis, tangentU, tangentV, Zero<Float4>()) * zeroW(direction);
        alignas(YMM_ALIGNMENT) Float intensities[Float8::SIZE];
        store(profile->intensities(Float8(x(inFrame)), Float8(y(inFrame)), Float8(z(inFrame))), intensities);
        return intensities[0];
    }
}
