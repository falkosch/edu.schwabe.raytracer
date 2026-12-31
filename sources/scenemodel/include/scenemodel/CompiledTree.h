#pragma once

#include <primitives/AxisAlignedBoundingBox.h>
#include <raytracing/geometry/forms/tree/Tree.h>
#include <raytracing/geometry/forms/tree/TreeParameters.h>
#include <vectorization.h>

namespace scenemodel
{
    // An object's tree as the scene has it: the index of the object in the model, what it was grown from as if it stood
    // on level ground and its bounds then (what clearings lie around), what it was grown from where it is and that
    // tree, which the object borrows, and the moss on its dead wood (mossy): its share and the trunk's radius in the
    // scene
    struct CompiledTree
    {
        vectorization::ASizeT object{};
        raytracer::TreeParameters parameters;
        primitives::AxisAlignedBoundingBox bounds;
        raytracer::TreeParameters shown;
        raytracer::Tree tree;
        vectorization::Float moss{};
        vectorization::Float thickness{};
    };
}
