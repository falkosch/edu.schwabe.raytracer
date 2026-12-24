#include "selection_box.h"
#include "stdafx.h"

namespace raytracerui
{
    namespace
    {
        Float4 toPoint(const Float3& values) noexcept
        {
            return convert<Float4>(values, One<Float>());
        }
    }

    std::optional<primitives::AxisAlignedBoundingBox> objectBox(const scenemodel::CompiledObjectInfo& object) noexcept
    {
        if (!object.compiled || object.infinite)
        {
            return std::nullopt;
        }
        return primitives::AxisAlignedBoundingBox(toPoint(object.boundsMin), toPoint(object.boundsMax));
    }

    std::optional<primitives::AxisAlignedBoundingBox> lightBox(
        const scenemodel::LightModel& light, const scenemodel::CompiledObjectInfo& glowingObject,
        const ScreenProjection& projection
    ) noexcept
    {
        // a cube around the point that shows PointLightBoxPixels wide
        const auto standIn = [&](const Float3& point) -> std::optional<primitives::AxisAlignedBoundingBox>
        {
            const auto center = toPoint(point);
            const auto depth = projection.depth(center);
            if (!(depth > Zero<Float>()))
            {
                return std::nullopt;
            }
            const auto half = Half<Float>() * PointLightBoxPixels * projection.pixelSize(depth);
            const auto extent = Float4(half, half, half, Zero<Float>());
            return primitives::AxisAlignedBoundingBox(center - extent, center + extent);
        };
        switch (light.type)
        {
        case scenemodel::LightType::Point:
            return standIn(light.position);
        case scenemodel::LightType::Photometric:
            // its opening's glowing object, or a point without one
            return glowingObject.compiled ? objectBox(glowingObject) : standIn(light.position);
        case scenemodel::LightType::Directional:
            return light.anchor ? standIn(*light.anchor) : std::nullopt;
        case scenemodel::LightType::Sphere:
        case scenemodel::LightType::Box:
        case scenemodel::LightType::Spot:
        case scenemodel::LightType::Disc:
        case scenemodel::LightType::Tube:
        case scenemodel::LightType::Form:
            return objectBox(glowingObject);
        default:
            return std::nullopt;
        }
    }

    bool showsPortals(const scenemodel::SceneModel& model) noexcept
    {
        return model.background.kind != scenemodel::BackgroundKind::Color;
    }

    std::array<Float4, 4> portalCorners(const scenemodel::PortalModel& portal) noexcept
    {
        const auto orientation = scenemodel::orientationOf(portal.rotation);
        const auto center = toPoint(portal.position);
        const auto alongX = zeroW(orientation * OneX<Float4>()) * Float4(Half<Float>() * x(portal.size));
        const auto alongY = zeroW(orientation * OneY<Float4>()) * Float4(Half<Float>() * y(portal.size));
        return {center - alongX - alongY, center + alongX - alongY, center + alongX + alongY, center - alongX + alongY};
    }

    Float4 portalNormal(const scenemodel::PortalModel& portal) noexcept
    {
        return normalize3(zeroW(scenemodel::orientationOf(portal.rotation) * OneZ<Float4>()));
    }

    std::optional<Float>
    portalCrossing(const scenemodel::PortalModel& portal, const Float4& from, const Float4& through) noexcept
    {
        const auto corners = portalCorners(portal);
        const auto alongX = corners[1] - corners[0];
        const auto alongY = corners[3] - corners[0];
        const auto normal = cross3(alongX, alongY);
        const auto direction = through - from;
        const auto approach = dot3(direction, normal);
        if (approach == Zero<Float>())
        {
            return std::nullopt;
        }
        const auto distance = dot3(corners[0] - from, normal) / approach;
        if (!(distance >= One<Float>()))
        {
            return std::nullopt;
        }
        // the crossing in the rectangle's own coordinates, 0 to 1 along each edge
        const auto offset = from + direction * Float4(distance) - corners[0];
        const auto u = dot3(offset, alongX) / dot3(alongX, alongX);
        const auto v = dot3(offset, alongY) / dot3(alongY, alongY);
        if (!(u >= Zero<Float>() && u <= One<Float>() && v >= Zero<Float>() && v <= One<Float>()))
        {
            return std::nullopt;
        }
        return distance;
    }

    std::optional<primitives::AxisAlignedBoundingBox> selectionBox(
        const SceneSession& session, const SceneSelection& item, const ScreenProjection& projection
    )
    {
        const auto& model = session.model();
        if (item.kind == SelectionKind::Object && item.index < model.objects.size())
        {
            return objectBox(session.objectInfo(item.index));
        }
        if (item.kind == SelectionKind::Light && item.index < model.lights.size())
        {
            return lightBox(model.lights[item.index], session.lightInfo(item.index), projection);
        }
        return std::nullopt;
    }
}
