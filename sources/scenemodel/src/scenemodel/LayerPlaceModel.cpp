#include "scenemodel/LayerPlaceModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    bool LayerPlaceModel::patched() const noexcept
    {
        return patchSize > Zero<Float>();
    }
}
