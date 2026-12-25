#include "raytracing/geometry/forms/csg/CSGLayerOperand.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/transform_matrix.h"

#include <cassert>
#include <utility>

namespace raytracer
{
    CSGLayerOperand::CSGLayerOperand(
        std::unique_ptr<const Form> formIn, const TransformInfo& transform, const bool cutoutIn
    )
        : form(formIn.release()), offset(OneW<Float4>()), cutout(cutoutIn), placed(), owned(true)
    {
        place(transform);
    }

    CSGLayerOperand::CSGLayerOperand(const Form* borrowed, const TransformInfo& transform, const bool cutoutIn)
        : form(borrowed), offset(OneW<Float4>()), cutout(cutoutIn), placed(), owned(false)
    {
        place(transform);
    }

    void CSGLayerOperand::place(const TransformInfo& transform)
    {
        assert(form && form->isSolid() && !form->isInfinite());
        // turned, stretched or mirrored (which turns its normals around)
        const auto needsMatrices = !allTrue(transform.rotation == Zero<Float3>())
            || !allTrue(transform.scale == xxx(transform.scale)) || !(x(transform.scale) > Zero<Float>());
        placed = needsMatrices || !allTrue(transform.translation == Zero<Float3>())
            || !allTrue(transform.scale == One<Float3>());
        if (!placed)
        {
            bounding = form->getBounding();
            return;
        }
        const auto modelMatrix = transformMatrix(transform);
        bounding = primitives::transform(form->getBounding(), modelMatrix);
        if (needsMatrices)
        {
            auto both = std::make_unique<MFloat4x4[]>(2);
            both[0] = modelMatrix;
            both[1] = transpose(inverse(modelMatrix));
            matrices = std::move(both);
            return;
        }
        offset = convert<Float4>(transform.translation, One<Float>() / x(transform.scale));
    }

    CSGLayerOperand::CSGLayerOperand(CSGLayerOperand&& other) noexcept
        : GeometryNode(std::move(other)), form(std::exchange(other.form, nullptr)),
          matrices(std::move(other.matrices)), offset(other.offset), bounding(other.bounding), cutout(other.cutout),
          placed(other.placed), owned(std::exchange(other.owned, false)), material(other.material)
    {
    }

    CSGLayerOperand& CSGLayerOperand::operator=(CSGLayerOperand&& other) noexcept
    {
        if (this != &other)
        {
            if (owned)
            {
                delete form;
            }
            GeometryNode::operator=(std::move(other));
            form = std::exchange(other.form, nullptr);
            matrices = std::move(other.matrices);
            offset = other.offset;
            bounding = other.bounding;
            cutout = other.cutout;
            placed = other.placed;
            owned = std::exchange(other.owned, false);
            material = other.material;
        }
        return *this;
    }

    CSGLayerOperand::~CSGLayerOperand()
    {
        if (owned)
        {
            delete form;
        }
    }

    const Form& CSGLayerOperand::getForm() const noexcept
    {
        return *form;
    }

    bool CSGLayerOperand::isBorrowed() const noexcept
    {
        return !owned;
    }

    bool CSGLayerOperand::isCutout() const noexcept
    {
        return cutout;
    }

    bool CSGLayerOperand::isPlaced() const noexcept
    {
        return placed;
    }

    bool CSGLayerOperand::hasMatrices() const noexcept
    {
        return matrices != nullptr;
    }

    const AxisAlignedBoundingBox& CSGLayerOperand::getBounding() const noexcept
    {
        return bounding;
    }

    MFloat4x4 CSGLayerOperand::getModelMatrix() const noexcept
    {
        if (!placed)
        {
            return Identity<MFloat4x4>();
        }
        if (matrices)
        {
            return matrices[0];
        }
        return vectorization::scale(
            vectorization::translate(Identity<MFloat4x4>(), convert<Float3>(offset)),
            convert<Float3>(One<Float4>() / wwww(offset))
        );
    }

    RayCast CSGLayerOperand::toFormSpace(const RayCast& rayCast) const noexcept
    {
        if (!placed)
        {
            return rayCast;
        }
        if (matrices)
        {
            // (v * M is M's transpose times v: the inverse of the model matrix times the point and the direction)
            const auto& transposeInverse = matrices[1];
            return RayCast(
                Ray(rayCast.ray.origin * transposeInverse, rayCast.ray.direction * transposeInverse),
                rayCast.cullingMask, rayCast.originIds, rayCast.maxDistance
            );
        }
        const auto reciprocalScale = wwww(offset);
        return RayCast(
            Ray((rayCast.ray.origin - zeroW(offset)) * oneW(reciprocalScale), rayCast.ray.direction * reciprocalScale),
            rayCast.cullingMask, rayCast.originIds, rayCast.maxDistance
        );
    }

    Float4 CSGLayerOperand::toLayerSpace(const Float4& normal) const noexcept
    {
        // moved and scaled alike along each axis, the normals keep their directions
        return matrices ? normalize3(matrices[1] * normal) : normal;
    }

    SurfaceDifferentials
    CSGLayerOperand::toLayerSpace(const SurfaceDifferentials& differentials, const Float4& normal) const noexcept
    {
        if (!placed)
        {
            return differentials;
        }
        if (matrices)
        {
            return differentials.placed(matrices[1], normal);
        }
        // moved and scaled alike along each axis: all of it is per unit of length
        const auto reciprocalScale = wwww(offset);
        return {
            differentials.uGradient * reciprocalScale, differentials.vGradient * reciprocalScale,
            differentials.curvature * x(reciprocalScale)
        };
    }

    void CSGLayerOperand::toLayerSpace(
        const RayCast& rayCast, const Float distance, FacetIntersection& intersection
    ) const noexcept
    {
        if (!placed)
        {
            return;
        }
        intersection.msVertex = point(rayCast.ray, distance);
        intersection.vertex = intersection.msVertex;
        intersection.msSurfaceNormal = toLayerSpace(intersection.msSurfaceNormal);
        intersection.surfaceNormal = intersection.msSurfaceNormal;
        intersection.smoothedNormal = toLayerSpace(intersection.smoothedNormal);
    }

    AxisAlignedBoundingBox CSGLayerOperand::includeInBounding(const AxisAlignedBoundingBox& aabb) const noexcept
    {
        return extendBy(aabb, bounding);
    }

    bool CSGLayerOperand::overlaps(const AxisAlignedBoundingBox& aabb) const noexcept
    {
        return primitives::overlaps(aabb, bounding);
    }

    Float CSGLayerOperand::getIndividualIntersectionCosts() const noexcept
    {
        return form->getSpanCosts() + SweepCosts;
    }

    Float CSGLayerOperand::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto distance = form->findNearestIntersection(toFormSpace(rayCast), originIntersection, intersectionOut);
        if (distance < rayCast.maxDistance)
        {
            toLayerSpace(rayCast, distance, intersectionOut);
        }
        return distance;
    }

    Float CSGLayerOperand::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, originIntersection, intersectionOut);
    }

    UInt_32 CSGLayerOperand::getMaterial() const noexcept
    {
        return material;
    }

    void CSGLayerOperand::setMaterial(const UInt_32 value) noexcept
    {
        material = value;
    }
}
