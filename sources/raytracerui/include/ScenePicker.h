#pragma once

#include "InteractionMode.h"
#include "SceneSelection.h"
#include "SceneSession.h"
#include "ScreenProjection.h"

#include <raytracing/common/PassIndexMap.h>

#include <memory>

namespace raytracerui
{
    using namespace vectorization;

    // What the cursor points at in the image shown: the model's light or object its pixel shows (by the image's pass
    // index map, while the model's lights and objects keep the numbers they had for the image), or the box a point
    // light, a directional light's anchor (lightBox) or a fog (fogHandle) stands in by, which doesn't show in the image
    class ScenePicker
    {
    public:
        // The pass index map of the image shown, rendered from the model of that layout (SceneSession::compiledLayout)
        void setImage(std::shared_ptr<const raytracer::PassIndexMap> passIndexMap, ASizeT layout) noexcept;

        // What the mode picks at the window position: Object mode the model's fogs by the handles at their middles (the
        // nearest one first, before anything in the image) and its objects, then, where the image shows no object
        // there, the fogs by their boxes (the nearest whose box the cursor's ray meets), Light mode
        // its lights (sphere, box and spot lights by their glowing objects, point lights and directional lights'
        // anchors by their boxes, the nearest box first, before anything in the image; then the background's portals,
        // the first whose rectangle the cursor's ray passes through), Camera mode nothing. Nothing where the cursor
        // points at none of these; a pixel of an image whose layout the model has left picks no light or object.
        [[nodiscard]] SceneSelection pick(
            const Float2& window, InteractionMode mode, const SceneSession& session, const ScreenProjection& projection
        ) const noexcept;

    private:
        std::shared_ptr<const raytracer::PassIndexMap> map;
        ASizeT mapLayout{};
    };
}
