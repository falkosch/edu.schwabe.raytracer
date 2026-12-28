#include "raytracing/shading/caustics/CausticCaster.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/transform_matrix.h"
#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/LightInfo.h"

#include <array>

namespace raytracer
{
    CausticCaster::CausticCaster(const SceneObject& object) noexcept
        : sceneObject(&object), middles(Zero<Float3x8>()), halfEdgesU(Zero<Float3x8>()),
          halfEdgesV(Zero<Float3x8>()), normals(Zero<Float3x8>()), areas(Zero<Float8>())
    {
        // the form's box a little larger, so that no face lies on the form's surface, and a flat form's not flat
        constexpr auto Margin = static_cast<Float>(1e-3);
        const auto& bounding = object.getForm()->getBounding();
        const auto placement = transformMatrix(object.getTransform());
        const auto center = Half<Float4>() * (bounding.minimum + bounding.maximum);
        const auto largest = max3(bounding.maximum - bounding.minimum);
        const auto half =
            Half<Float4>() * (bounding.maximum - bounding.minimum) + Float4(max(largest, Epsilon<Float>()) * Margin);

        const auto middle = convert<Float3>(placement * oneW(center));
        const auto axes = std::array{
            convert<Float3>(placement * (half * OneX<Float4>())), convert<Float3>(placement * (half * OneY<Float4>())),
            convert<Float3>(placement * (half * OneZ<Float4>()))
        };
        for (auto face = Zero<ASizeT>(); face < ASizeT{6}; ++face)
        {
            const auto axis = face / 2;
            const auto side = face % 2 == 0 ? axes[axis] : -axes[axis];
            const auto& u = axes[(axis + 1) % 3];
            const auto& v = axes[(axis + 2) % 3];
            const auto across = cross(u, v);
            const auto size = length(across);
            const auto put = [face](Float3x8& lanes, const Float3& value)
            {
                lanes.soaX[face] = x(value);
                lanes.soaY[face] = y(value);
                lanes.soaZ[face] = z(value);
            };
            if (!(size > Zero<Float>()))
            {
                continue;
            }
            const auto normal = across / Float3(size);
            put(middles, middle + side);
            put(halfEdgesU, u);
            put(halfEdgesV, v);
            put(normals, select(dotv(normal, side) < Zero<Float3>(), -normal, normal));
            areas[face] = static_cast<Float>(4) * size;
        }
    }

    CausticCaster::Point
    CausticCaster::pointTowards(const LightInfo& light, const Float xiX, const Float xiY) const noexcept
    {
        // A face's share: its area as the light's middle sees it; a little for those that look away from it, which a
        // part of the light may see
        const auto distant = light.isDirectional();
        const auto toLight = distant ? Float3x8(convert<Float3>(light.direction))
                                     : normalize(Float3x8(convert<Float3>(light.position)) - middles);
        const auto away = Float8(distant ? static_cast<Float>(0.005) : static_cast<Float>(0.1));
        const auto weights = areas * (max(dot(toLight, normals), Zero<Float8>()) + away);
        const auto total = horizontalSum(weights);
        auto point = Point();
        if (!(total > Zero<Float>()))
        {
            return point;
        }
        auto left = xiX * total;
        auto face = argmax(weights);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            if (left < weights[lane])
            {
                face = lane;
                break;
            }
            left -= weights[lane];
        }
        const auto u = Two<Float>() * clamp(left / weights[face], Zero<Float>(), One<Float>()) - One<Float>();
        const auto v = Two<Float>() * xiY - One<Float>();
        point.position = oneW(
            convert<Float4>(aos(middles, face) + aos(halfEdgesU, face) * Float3(u) + aos(halfEdgesV, face) * Float3(v))
        );
        point.normal = zeroW(convert<Float4>(aos(normals, face)));
        point.density = weights[face] / (total * areas[face]);
        return point;
    }

    bool CausticCaster::contains(const Float4& point) const noexcept
    {
        const auto outside = dot(Float3x8(convert<Float3>(point)) - middles, normals) > Zero<Float8>();
        return !anyTrue(outside);
    }

    const SceneObject& CausticCaster::object() const noexcept
    {
        return *sceneObject;
    }

    Float CausticCaster::strength() const noexcept
    {
        return sceneObject->causticStrength();
    }
}
