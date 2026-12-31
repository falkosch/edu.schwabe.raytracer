#pragma once

#include "ConvexEmitter.h"
#include "FacetEmitter.h"
#include "FacetTreeEmitter.h"
#include "LightParts.h"
#include "TubeEmitter.h"

#include "../geometry/forms/Form.h"

#include <vectorization.h>

#include <memory>
#include <optional>
#include <variant>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The shape of a form light (LightInfo::form) around the light's position, Lambertian: any form of an object but
    // the plane, scaled and rotated, glowing outwards from its whole surface (a disc from its front). The light's
    // emittance is its radiance. How it lights a point depends on the form: a convex one as its outline (ConvexEmitter,
    // SpotLightPatch), a torus, capped torus or link from the points of its tube that face the point (TubeEmitter), a
    // flat-sided one by its facets, Goursat's surface and a lathe by facets that stand for them (FacetEmitter), a mesh
    // or a CSG form of more facets than that weighs at every hit by a tree over them (FacetTreeEmitter; all these
    // through SurfaceLightView).
    struct FormLightGeometry
    {
        // the form, whose surface the shadow rays end at
        std::shared_ptr<const Form> form;

        // where it is a part of another form (formPart), a glowing object's: that form, which must outlive it, and the
        // material
        const Form* whole{};
        UInt_32 material{};

        // from the form's space to the world's around the light's position (a matrix without a translation), the same
        // transposed, the inverse and the inverse transposed
        MFloat4x4 model;
        MFloat4x4 transposedModel;
        MFloat4x4 inverseModel;
        MFloat4x4 transposedInverseModel;

        std::variant<ConvexEmitter, TubeEmitter, FacetEmitter, FacetTreeEmitter> emitter;

        // half the form's longest extent, along it in the world, and the radius of a sphere around the light's position
        // that holds the form
        Float4 longestHalfExtent;
        Float boundingRadius;

        // by how much the model scales volumes
        Float volumeScale;

        // The area of a convex solid that sends as much light: its own without the part of its light that the form
        // itself is in the way of, a disc's front
        Float emittingArea;

        // The parts of a form whose light doesn't come from about its middle: of rings, meshes and CSG forms, and of
        // long convex ones. None for the others
        LightParts parts;

        // The form as a light's shape, or none for one that can't be: a plane, a CSG form that isn't finite or whose
        // facets don't stand for its surface
        [[nodiscard]] static std::optional<FormLightGeometry>
        of(std::shared_ptr<const Form> form, const MFloat4x4& model);

        // Its emitter if it lights as its outline, else null
        [[nodiscard]] const ConvexEmitter* convex() const noexcept;

        // The distances along 8 rays from a point outside it (relative to its center) in unit directions to where they
        // meet it, infinite where they miss it
        [[nodiscard]] Float8 distances(
            const Float4& fromCenter, const Float3x8& directions, ASizeT count = Float8::SIZE
        ) const noexcept;

        // The distances to where they leave it for the first time
        [[nodiscard]] Float8 exitDistances(
            const Float4& fromCenter, const Float3x8& directions, ASizeT count = Float8::SIZE
        ) const noexcept;

        // The distance along one ray
        [[nodiscard]] Float distance(const Float4& fromCenter, const Float4& direction) const noexcept;

        // Where one such ray meets the form: its texture coordinates and its smoothed unit normal there in the world, on
        // the side that the ray comes from; a normal of 0 where the ray misses it or has no direction
        struct SurfacePoint
        {
            Float4 coordinates;
            Float4 normal;
            bool found;
        };

        [[nodiscard]] SurfacePoint surfaceAt(const Float4& fromCenter, const Float4& direction) const noexcept;

        // Whether the ray from a point (relative to its center) over the distance in the direction ends on its surface,
        // within the tolerance, where it glows towards the point
        [[nodiscard]] bool
        glowsAt(const Float4& fromCenter, const Float4& direction, Float distance, Float tolerance) const noexcept;

    private:
        // The distances to the nearest side of the surface that the culling orientation leaves (none culled: 0)
        [[nodiscard]] Float8
        seenDistances(
            const Float4& fromCenter, const Float3x8& directions, Int cullingOrientation, ASizeT count
        ) const noexcept;
    };
}
