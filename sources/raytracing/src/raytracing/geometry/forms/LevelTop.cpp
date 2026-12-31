#include "raytracing/geometry/forms/LevelTop.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/CappedCone.h"
#include "raytracing/geometry/forms/Disc.h"
#include "raytracing/geometry/forms/HexagonalPrism.h"
#include "raytracing/geometry/forms/Plane.h"

namespace raytracer
{
    namespace
    {
        // The cosine of the angle by which it may lean: about half a degree
        constexpr auto Level = static_cast<Float>(0.99995);
    }

    std::optional<LevelTop> LevelTop::of(const Form& form, const Float4& up) noexcept
    {
        if (const auto* const plane = dynamic_cast<const Plane*>(&form))
        {
            const auto normal = zeroW(plane->plane.normalDistance);
            const auto perLength = One<Float>() / length3(normal);
            if (!(dot3(normal, up) * perLength > Level))
            {
                return {};
            }
            const auto height = -w(plane->plane.normalDistance) * perLength;
            return LevelTop{Kind::Endless, normal * Float4(perLength), height, height};
        }
        // the axis next to it
        const auto axis = zeroW(axisAlignedNormal3(up));
        if (!(dot3(axis, up) > Level))
        {
            return {};
        }
        if (const auto* const box = dynamic_cast<const Box*>(&form))
        {
            const auto one = dot3(box->bounding.minimum, axis);
            const auto other = dot3(box->bounding.maximum, axis);
            return LevelTop{Kind::Prism, axis, max(one, other), min(one, other)};
        }
        if (!(vectorization::abs(y(axis)) > Half<Float>()))
        {
            return {};
        }
        if (dynamic_cast<const Disc*>(&form))
        {
            return LevelTop{Kind::Sheet, axis, Zero<Float>(), Zero<Float>()};
        }
        const auto* const cone = dynamic_cast<const CappedCone*>(&form);
        if ((cone && cone->geometry.bottomRadius == cone->geometry.topRadius)
            || dynamic_cast<const HexagonalPrism*>(&form))
        {
            return LevelTop{Kind::Prism, axis, One<Float>(), NegativeOne<Float>()};
        }
        return {};
    }
}
