#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What is left of a stem (TreeStems::parts): from where to where along its whole length, and how it fell
    // (FallMotions)
    struct StemPart
    {
        Int stem{};
        Float from{};
        Float to{One<Float>()};
        Int motion{};
    };
}
