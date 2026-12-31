#pragma once

#include "MaterialModel.h"

#include <vectorization.h>

namespace scenemodel
{
    // The material with moss on it: a layer over its colour and its bumps (ChannelKind::Layers) where the surface
    // faces up, so that it lies on trunks and stumps and leaves walls and undersides alone. cover: the share of it that
    // has grown over, 0 to 1, in patches that spread and reach further down the sides; thickness: how large the
    // patches are and how high the moss grows go by it (a trunk's radius); seed: other patches. Materials without a
    // diffuse colour stay as they are
    [[nodiscard]] MaterialModel mossy(const MaterialModel& material, Float cover, Float thickness, int seed);
}
