#pragma once

#include "FormKind.h"
#include "Vector2.h"

#include <raytracing/geometry/forms/BoxTextureMapping.h>

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // The form of an object, of the size FormKind tells; the placement scales it. The parameters are the proportions a
    // scale can't give it; those that don't fit together (a rounding larger than the box) are taken as far as they do
    struct FormModel
    {
        FormKind kind{FormKind::Sphere};

        // Box: how its faces map textures
        raytracer::BoxTextureMapping boxMapping{raytracer::BoxTextureMapping::PerFace};

        // Mesh: the file in data/meshes, without .off, and the size its largest extent is scaled to (before the
        // placement's scale); 0 keeps the mesh's own size (meshes load with their smallest extent as 1)
        std::string mesh;
        Float fit{};

        // Cone and round cone: the radii at the two ends (a round cone's ends are spheres, their radii at most 1)
        Float bottomRadius{0.6f};
        Float topRadius{0.3f};

        // Capsule (at most 1) and rounded cylinder
        Float radius{0.5f};

        // Round box and rounded cylinder: the radius of the edges, at most half the smallest side
        Float rounding{0.2f};

        // Round box: the whole sides along x, y and z, with the rounding
        Float3 size{2.f, 2.f, 2.f};

        // Torus, capped torus and link: the tube's radius, at most 0.5 (a link's a quarter of its width)
        Float tubeRadius{0.25f};

        // Capped torus: how far around it goes, in degrees between its ends' centers
        Float angle{270.f};

        // Link: its whole width along z, at most 2 (its length)
        Float width{1.f};

        // Pyramid: the whole sides along x and z
        Vector2 bottomSize{2.f, 2.f};
        Vector2 topSize{0.f, 0.f};

        // Goursat: from -1 (round) over 0 (the quartic sphere), 0.37 (hollow inside) and 0.41 (a hole in each face) to
        // 0.5 (eight parts) and 0.9
        Float hollowness{0.45f};

        // The form as a scene file names it without parameters: each kind with proportions that show what it is
        static FormModel of(FormKind kind);

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        bool operator==(const FormModel& other) const;
    };
}
