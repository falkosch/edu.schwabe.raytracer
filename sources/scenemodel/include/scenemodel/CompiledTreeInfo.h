#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // What came of an object's tree, for the explorer: how many branches (its trunks among them) and leaves it has,
    // whether some were left out (raytracer::TreeParameters::MaxFacets), what it takes and how long it took
    struct CompiledTreeInfo
    {
        ASizeT branches{};
        ASizeT leaves{};
        bool limited{};
        ASizeT bytes{};
        Float_64 seconds{};
    };
}
