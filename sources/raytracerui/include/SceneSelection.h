#pragma once

#include "SelectionKind.h"

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // The light, object, portal or fog selected in the scene explorer, by its index in the scene model; Light and
    // Object mode drag it (Light mode the portals too, Object mode the fogs)
    struct SceneSelection
    {
        SelectionKind kind{SelectionKind::None};
        ASizeT index{};

        [[nodiscard]] bool operator==(const SceneSelection&) const = default;
    };
}
