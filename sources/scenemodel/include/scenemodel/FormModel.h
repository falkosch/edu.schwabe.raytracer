#pragma once

#include "FormKind.h"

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
        Float bottomRadius{static_cast<Float>(0.6)};
        Float topRadius{static_cast<Float>(0.3)};

        // Capsule (at most 1) and rounded cylinder
        Float radius{Half<Float>()};

        // Round box and rounded cylinder: the radius of the edges, at most half the smallest side
        Float rounding{static_cast<Float>(0.2)};

        // Round box: the whole sides along x, y and z, with the rounding
        Float3 size{Two<Float3>()};

        // Torus, capped torus and link: the tube's radius, at most 0.5 (a link's a quarter of its width)
        Float tubeRadius{static_cast<Float>(0.25)};

        // Capped torus: how far around it goes, in degrees between its ends' centers
        Float angle{static_cast<Float>(270)};

        // Link: its whole width along z, at most 2 (its length)
        Float width{One<Float>()};

        // Goursat: from -1 (round) over 0 (the quartic sphere), 0.37 (hollow inside) and 0.41 (a hole in each face) to
        // 0.5 (eight parts) and 0.9
        Float hollowness{static_cast<Float>(0.45)};

        // Pyramid: the whole sides along x and z
        Float2 bottomSize{Two<Float2>()};
        Float2 topSize{};


        // The form as a scene file names it without parameters: each kind with proportions that show what it is
        [[nodiscard]] static FormModel of(FormKind kind);

        // Compares every member (Float2's and Float3's == yield a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const FormModel& other) const noexcept;
    };
}
