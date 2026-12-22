#include "ScenePicker.h"
#include "stdafx.h"

#include "selection_box.h"

#include <limits>

namespace raytracerui
{
    void
    ScenePicker::setImage(std::shared_ptr<const raytracer::PassIndexMap> passIndexMap, const ASizeT layout) noexcept
    {
        map = std::move(passIndexMap);
        mapLayout = layout;
    }

    SceneSelection ScenePicker::pick(
        const Float2& window, const InteractionMode mode, const SceneSession& session,
        const ScreenProjection& projection
    ) const noexcept
    {
        // Camera mode leaves the lights and objects alone
        if (mode == InteractionMode::Camera)
        {
            return {};
        }
        const auto& model = session.model();
        const auto picksLights = mode == InteractionMode::Light;
        const auto picksObjects = mode == InteractionMode::Object;

        if (picksLights)
        {
            // the boxes of point lights, of photometric lights without an opening (those with one by their glowing
            // objects, below) and of directional lights' anchors, the nearest one under the cursor
            auto nearest = std::numeric_limits<Float>::max();
            auto picked = SceneSelection{};
            for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
            {
                const auto& light = model.lights[index];
                const auto anchored = light.type == scenemodel::LightType::Directional && light.anchor;
                const auto pointLike = light.type == scenemodel::LightType::Point
                    || (light.type == scenemodel::LightType::Photometric && !session.lightInfo(index).compiled);
                if (!pointLike && !anchored)
                {
                    continue;
                }
                const auto box = lightBox(light, {}, projection);
                if (const auto bounds = box ? projection.windowBounds(*box) : std::nullopt;
                    !bounds || x(window) < x(bounds->first) || x(window) > x(bounds->second)
                    || y(window) < y(bounds->first) || y(window) > y(bounds->second))
                {
                    continue;
                }
                const auto& center = anchored ? *light.anchor : light.position;
                if (const auto depth = projection.depth(Float4(center[0], center[1], center[2], One<Float>()));
                    depth < nearest)
                {
                    nearest = depth;
                    picked = {SelectionKind::Light, index};
                }
            }
            if (picked.kind != SelectionKind::None)
            {
                return picked;
            }
        }

        // what the image shows at the cursor, while the model numbers its lights and objects as it did for the image
        if (!map || mapLayout != session.layout())
        {
            return {};
        }
        const auto pixel = projection.imagePixel(window, map->getResolution());
        if (!pixel)
        {
            return {};
        }
        const auto passIndex = map->at(x(*pixel), y(*pixel));
        if (const auto object = scenemodel::objectOfPassIndex(passIndex);
            picksObjects && object && *object < model.objects.size())
        {
            return {SelectionKind::Object, *object};
        }
        if (const auto light = scenemodel::lightOfPassIndex(passIndex);
            picksLights && light && *light < model.lights.size())
        {
            return {SelectionKind::Light, *light};
        }
        return {};
    }
}
