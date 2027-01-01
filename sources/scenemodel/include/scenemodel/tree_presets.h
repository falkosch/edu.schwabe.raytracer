#pragma once

#include "PlantModel.h"
#include "TreePreset.h"

namespace scenemodel
{
    // The tree of the kind with its bark and its leaves, in metres. The leaves are measured ones (the leaf spectra of
    // data/spectra, read from the working directory: what they reflect and what they let through), or of a picked
    // colour where those files aren't there
    [[nodiscard]] PlantModel treePreset(TreePreset preset);

    // The kind's tree alone, which reads no file: for what asks often (which preset a tree is, every frame)
    [[nodiscard]] TreeModel treePresetForm(TreePreset preset);
}
