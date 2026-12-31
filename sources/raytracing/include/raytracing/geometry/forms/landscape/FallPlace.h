#pragma once

#include <vectorization.h>

namespace raytracer
{
    // How a tree that falls comes to lie on a landscape (findFall): the way it falls, in degrees from +x towards +z,
    // and how steeply the ground carries it that way, in degrees (above 0: up)
    struct FallPlace
    {
        vectorization::Float direction{};
        vectorization::Float slope{};
    };
}
