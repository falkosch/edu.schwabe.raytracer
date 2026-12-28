#pragma once

#include "SceneSelection.h"
#include "SceneSession.h"
#include "ScreenProjection.h"

#include <primitives.h>
#include <scenemodel.h>

#include <array>
#include <optional>

namespace raytracerui
{
    using namespace vectorization;

    // How wide a point light's box (and a directional light's at its anchor, a fog's handle) shows in the window,
    // wherever it is
    constexpr auto PointLightBoxPixels = static_cast<Float>(20);

    // A cube that shows PointLightBoxPixels wide in the window around the point: what stands in for something there
    // that doesn't show; nullopt behind the camera
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox>
    standInBox(const Float3& point, const ScreenProjection& projection) noexcept;

    // The box of an object (its bounds in the world, as compiled last); nullopt for planes (infinite) and objects that
    // weren't compiled
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox>
    objectBox(const scenemodel::CompiledObjectInfo& object) noexcept;

    // The box of a light: its glowing object's bounds (sphere, box and spot lights, as compiled last), or a cube that
    // shows PointLightBoxPixels wide in the window around a point light or a directional light's anchor (its stand-in,
    // which the cursor picks it by); nullopt for directional lights without an anchor and stand-ins behind the camera
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox> lightBox(
        const scenemodel::LightModel& light, const scenemodel::CompiledObjectInfo& glowingObject,
        const ScreenProjection& projection
    ) noexcept;

    // The box around a fog (its bounds in the world, as compiled last), or around the handle at its middle that the
    // cursor picks it by (a stand-in: a fog has no surface); nullopt for fogs that are everywhere, which have no place,
    // the box also for those without bounds (all behind a plane) or without a solid form
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox>
    fogBox(const scenemodel::FogModel& fog, const scenemodel::CompiledObjectInfo& volume) noexcept;
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox>
    fogHandle(const scenemodel::FogModel& fog, const ScreenProjection& projection) noexcept;

    // Whether the model's background takes portals (an environment image, a sky or a colour that lights as an
    // environment light; another colour has none that count)
    [[nodiscard]] bool showsPortals(const scenemodel::SceneModel& model) noexcept;

    // The corners of a portal's rectangle in the world, counterclockwise seen from the side it faces (the room's)
    [[nodiscard]] std::array<Float4, 4> portalCorners(const scenemodel::PortalModel& portal) noexcept;

    // The direction a portal faces (a unit vector): the room's side
    [[nodiscard]] Float4 portalNormal(const scenemodel::PortalModel& portal) noexcept;

    // How far along the ray from the point through the other (1 at that one) it passes through the portal's
    // rectangle, from either side; nullopt where it doesn't, or not beyond the second point
    [[nodiscard]] std::optional<Float>
    portalCrossing(const scenemodel::PortalModel& portal, const Float4& from, const Float4& through) noexcept;

    // The box of the selected light, object or fog, which the overlay draws; nullopt where it has none or names nothing
    // of the session's model
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox> selectionBox(
        const SceneSession& session, const SceneSelection& item, const ScreenProjection& projection
    );
}
