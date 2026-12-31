#pragma once

#include "CompiledPlantsInfo.h"

#include <vectorization.h>

#include <optional>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What came of an object's landscape, for the explorer: its lowest and highest ground and the height of each of
    // its clearings, in its own space (none where one levels nothing), what it takes and how long it took, whether its
    // cuts are missing (one isn't a finite solid), and the kinds of plants on it with how long it took to find their
    // places
    struct CompiledLandscapeInfo
    {
        Float lowest{};
        Float highest{};
        std::vector<std::optional<Float>> clearingHeights;
        ASizeT bytes{};
        Float_64 seconds{};
        bool cutsMissing{};
        std::vector<CompiledPlantsInfo> plants;
        Float_64 plantSeconds{};
    };
}
