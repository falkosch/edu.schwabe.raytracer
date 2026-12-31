#pragma once

#include "raytracing/geometry/forms/tree/TreeParameters.h"

#include <vector>

namespace raytracer::test
{
    // A tree with a forked trunk, two levels of branches and oval leaves
    [[nodiscard]] TreeParameters broadleaf();

    // Trees that take every part of the parameters: broadleaf's, whorls and flat twigs with needles, many trunks with
    // lobed leaves right on them, hanging twigs, one without branches or leaves
    [[nodiscard]] std::vector<TreeParameters> treeKinds();
}
