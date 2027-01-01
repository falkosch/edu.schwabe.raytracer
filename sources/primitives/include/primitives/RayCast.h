#pragma once

#include "Ray.h"

namespace primitives
{
    using namespace vectorization;

    /**
     * Ray with culling orientation, origin ids, and a max distance
     */
    struct [[nodiscard]] RayCast
    {
        Ray ray;

        /**
         * @p .x indicates backface culling wanted
         * @p .y indicates front-face culling wanted
         * @p .z reserved
         * @p .w reserved
         */
        Float4::VectorBoolType cullingMask;
        Size2 originIds;
        Float maxDistance;

        /**
         * How wide the ray is at its origin and how much it grows per unit of the way (a cone's angle, below 0 where
         * it narrows): for surfaces that are partly there, whose share it covers (cutouts smaller than a pixel).
         * Everything else is hit at the ray itself. 0, the default: a ray without a width.
         */
        Float width;
        Float spread;

        /**
         * The objects the ray is inside of: their ids as originIds.x has them, 0 in the lanes without one, or null
         * for a ray that isn't known to be inside anything. Whoever tests objects against the ray may show it the
         * back faces of these and the front faces of the others (glass within glass); the forms' tests don't read it.
         */
        const Size4* insideIds;

        RayCast() noexcept;
        explicit RayCast(
            const Ray& ray, const Float4::VectorBoolType& cullingMask, const Size2& originIds, Float maxDistance
        ) noexcept;
    };

    // Note: changes the maxDistance to the max-value of its value-type instead of taking over the original maxDistance.
    RayCast
    toObjectSpace(const RayCast& rayCast, const MFloat4x4& transInvModelMatrix,
                  const Float4& objectSpaceOrigin) noexcept;
    RayCast toObjectSpace(const RayCast& rayCast, const MFloat4x4& inverseModelMatrix) noexcept;

    Float4::VectorBoolType backfaceCulledv(const RayCast& rayCast) noexcept;
    [[nodiscard]] bool backfaceCulled(const RayCast& rayCast) noexcept;

    Float4::VectorBoolType frontfaceCulledv(const RayCast& rayCast) noexcept;
    [[nodiscard]] bool frontfaceCulled(const RayCast& rayCast) noexcept;

    Float4::VectorBoolType notCulledv(const RayCast& rayCast) noexcept;
    [[nodiscard]] bool notCulled(const RayCast& rayCast) noexcept;

    [[nodiscard]] Int cullingOrientation(const RayCast& rayCast) noexcept;

    Float4::VectorBoolType cullingOrientationToMask(Int cullingOrientation) noexcept;

    /** Whether the object of the id is one of those the ray is inside of (RayCast::insideIds, which isn't null) */
    [[nodiscard]] bool insideOf(const RayCast& rayCast, Size2::ValueType id) noexcept;

    [[nodiscard]] bool selfOcclusion(const RayCast& rayCast, Size2::ValueType toCheckId) noexcept;

    [[nodiscard]] bool hasWidth(const RayCast& rayCast) noexcept;

    /** The ray's width at the distance t */
    [[nodiscard]] Float widthAt(const RayCast& rayCast, Float t) noexcept;

    [[nodiscard]] bool outOfReach(const RayCast& rayCast, Float t) noexcept;
    Float4::VectorBoolType outOfReach(const RayCast& rayCast, const Float4& t) noexcept;
    Float8::VectorBoolType outOfReach(const RayCast& rayCast, const Float8& t) noexcept;

    Float4 farPoint(const RayCast& rayCast) noexcept;
}
