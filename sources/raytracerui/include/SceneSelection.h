#pragma once

#include "SelectionKind.h"

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // The light, object or portal selected in the scene explorer, by its index in the scene model; Light and Object
    // mode drag it (Light mode the portals too)
    struct SceneSelection
    {
        SelectionKind kind{SelectionKind::None};
        ASizeT index{};

        [[nodiscard]] bool operator==(const SceneSelection&) const = default;
    };
}
