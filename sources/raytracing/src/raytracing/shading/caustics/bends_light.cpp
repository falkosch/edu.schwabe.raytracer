#include "raytracing/shading/caustics/bends_light.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float leastBend() noexcept
    {
        return static_cast<Float>(0.02);
    }

    bool bendsLight(const Float4& entryNormal, const Float4& exitNormal, const Float4& refractionEta) noexcept
    {
        // the outer normals of parallel faces point away from each other
        const auto wedge = entryNormal + exitNormal;
        const auto deviation = One<Float4>() - yyyy(refractionEta);
        const auto least = Float4(leastBend());
        return anyTrue(dot3v(wedge, wedge) * deviation * deviation > least * least);
    }
}
