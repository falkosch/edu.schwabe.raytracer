#pragma once

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // A slider for the most samples that something takes, 0 for all of them: all is at the right end, beyond 64, as the
    // best quality and the slowest, and not at the left, where every slider has its fastest setting. True where it
    // changed the count
    bool sliderUpToAll(const char* label, ASizeT& count);
}
