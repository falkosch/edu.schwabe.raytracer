#pragma once

namespace scenemodel
{
    // The form of an object: the unit sphere, the box from -1 to 1, the plane z = 0 facing +z, or a mesh file
    enum class FormKind
    {
        Sphere,
        Box,
        Plane,
        Mesh,
    };
}
