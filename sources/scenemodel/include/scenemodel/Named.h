#pragma once

#include <string_view>

namespace scenemodel
{
    // A value of an enumeration and its name in scene files (and on the command line)
    template <typename Enum>
    struct Named
    {
        Enum value;
        std::string_view name;
    };
}
