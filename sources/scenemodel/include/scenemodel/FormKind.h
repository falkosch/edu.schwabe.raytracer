#pragma once

namespace scenemodel
{
    // The form of an object, around its origin: those with an axis stand along y from -1 to 1
    enum class FormKind
    {
        // The unit sphere
        Sphere,

        // The box from -1 to 1
        Box,

        // The plane z = 0 facing +z
        Plane,

        // The disc of radius 1 in the plane y = 0, facing +y
        Disc,

        // The closed cylinder of radius 1
        Cylinder,

        // A closed cone, or its frustum
        Cone,

        // A cylinder with half spheres as its ends
        Capsule,

        // The hull of two spheres on the axis
        RoundCone,

        // A box with rounded edges and corners
        RoundBox,

        // A closed cylinder with rounded rims
        RoundedCylinder,

        // A ring of outer radius 1 around the y axis
        Torus,

        // A part of a ring with round ends, its middle at -z
        CappedTorus,

        // A chain's link: a ring lengthened along x, from -1 to 1
        Link,

        // A closed pyramid with a rectangular bottom, or its frustum
        Pyramid,

        // A ramp: half of the box, below the slope from the top of its -x side to the bottom of its +x side
        Wedge,

        // A regular triangle along y, one of its corners at -z
        TriangularPrism,

        // A regular hexagon along y, two of its corners at +x and -x
        HexagonalPrism,

        // A regular one with its corners on the axes
        Octahedron,

        // x^4 + y^4 + z^4 = 1, between the sphere and the box
        QuarticSphere,

        // Goursat's quartic surface: from a rounded box over a frame with holes (a tanglecube) to eight separate parts
        Goursat,

        // A solid of revolution: a profile of points turned around the y axis, as a lathe turns vases and glasses
        Lathe,

        // A mesh file
        Mesh,

        // A Boolean combination of two solids, each placed in the form's space (constructive solid geometry)
        CSG,

        // The union of solids without the union of others, the cutouts, each placed in the form's space and repeated on
        // a grid: constructive solid geometry of many solids
        CSGLayer,

        // A tube along a path: a polyline of points with a radius, round at its ends and its bends (capsules between
        // the points): neon letters and signs, wires, handrails
        TubePath,

        // A landscape that a seed generates: hills and valleys worn by rivers, as a solid block with the sea at y = 0
        Landscape,

        // A tree, a bush, a fern or a tuft of grass that a seed generates, standing on y = 0
        Tree,
    };
}
