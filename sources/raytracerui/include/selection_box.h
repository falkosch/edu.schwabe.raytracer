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

    // How wide a point light's box shows in the window, wherever the light is
    constexpr Float PointLightBoxPixels = 20.f;

    // The box of an object (its bounds in the world, as compiled last); nullopt for planes (infinite) and objects that
    // weren't compiled
    std::optional<primitives::AxisAlignedBoundingBox> objectBox(const scenemodel::CompiledObjectInfo& object);

    // The box of a light: its glowing object's bounds (sphere and box lights, as compiled last), or a cube around a
    // point or spot light that shows PointLightBoxPixels wide in the window (its stand-in, which the cursor picks it
    // by); nullopt for directional lights (no position) and point and spot lights behind the camera
    std::optional<primitives::AxisAlignedBoundingBox> lightBox(
        const scenemodel::LightModel& light, const scenemodel::CompiledObjectInfo& glowingObject,
        const ScreenProjection& projection
    );

    // The box of the selected light or object, which the overlay draws; nullopt where it has none or names nothing of
    // the session's model
    std::optional<primitives::AxisAlignedBoundingBox> selectionBox(
        const SceneSession& session, const SceneSelection& item, const ScreenProjection& projection
    );
}
