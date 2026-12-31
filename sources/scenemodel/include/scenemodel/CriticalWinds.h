#pragma once

#include <vectorization.h>

namespace scenemodel
{
    // The least wind at the treetops, in m/s, that tears a tree out with its roots, and that breaks its trunk
    struct CriticalWinds
    {
        vectorization::Float uproots{};
        vectorization::Float snaps{};
    };
}
