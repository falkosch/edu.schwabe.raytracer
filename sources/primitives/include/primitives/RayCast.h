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

    [[nodiscard]] bool selfOcclusion(const RayCast& rayCast, Size2::ValueType toCheckId) noexcept;

    [[nodiscard]] bool outOfReach(const RayCast& rayCast, Float t) noexcept;
    Float4::VectorBoolType outOfReach(const RayCast& rayCast, const Float4& t) noexcept;
    Float8::VectorBoolType outOfReach(const RayCast& rayCast, const Float8& t) noexcept;

    Float4 farPoint(const RayCast& rayCast) noexcept;
}
