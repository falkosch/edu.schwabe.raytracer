#pragma once

#include "SceneSelection.h"
#include "SceneSession.h"
#include "ScreenProjection.h"

#include <primitives.h>
#include <scenemodel.h>

#include <optional>

namespace raytracerui
{
    using namespace vectorization;

    // How wide a point light's box (and a directional light's at its anchor) shows in the window, wherever it is
    constexpr auto PointLightBoxPixels = static_cast<Float>(20);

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

    // The box of the selected light or object, which the overlay draws; nullopt where it has none or names nothing of
    // the session's model
    [[nodiscard]] std::optional<primitives::AxisAlignedBoundingBox> selectionBox(
        const SceneSession& session, const SceneSelection& item, const ScreenProjection& projection
    );
}
