#pragma once

#include <raytracing/geometry/forms/tree/Tree.h>
#include <raytracing/geometry/forms/tree/TreeParameters.h>
#include <vectorization.h>

namespace scenemodel
{
    // An object's tree as the scene has it: the index of the object in the model, what it was grown from and the tree,
    // which the object borrows
    struct CompiledTree
    {
        vectorization::ASizeT object{};
        raytracer::TreeParameters parameters;
        raytracer::Tree tree;
    };
}
