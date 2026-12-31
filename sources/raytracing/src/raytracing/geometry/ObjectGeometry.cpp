#include "raytracing/geometry/ObjectGeometry.h"
#include "../../stdafx.h"

#include "raytracing/geometry/transform_matrix.h"

namespace raytracer
{
    ObjectGeometry::ObjectGeometry() noexcept = default;

    ObjectGeometry::~ObjectGeometry() = default;

    Float ObjectGeometry::findMaterialCrossing(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, const UInt_32,
        FacetIntersection& intersectionOut, bool& within
    ) const noexcept
    {
        within = false;
        return findNearestIntersection(rayCast, originIntersection, intersectionOut);
    }

    SurfaceDifferentials ObjectGeometry::differentialsAt(
        const RayCast&, const FacetIntersection* const, const FacetIntersection&
    ) const noexcept
    {
        return {};
    }

    SurfaceDifferentials ObjectGeometry::differentialsAround(const FacetIntersection& hit) const noexcept
    {
        // from off the surface by more than the rounding of the point, and as far below it
        constexpr auto Nudge = static_cast<Float>(1e-4);
        const auto above = Nudge * (One<Float>() + length3(hit.vertex));
        const auto ray = RayCast(
            Ray(multiplyAdd(hit.surfaceNormal, Float4(above), hit.vertex), -hit.surfaceNormal),
            cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), above + above
        );
        return differentialsAt(ray, nullptr, hit);
    }

    Float4 ObjectGeometry::toSceneGradient(const Float4& gradient) const noexcept
    {
        return zeroW(transposeInverseModelMatrix * gradient);
    }

    Float4 ObjectGeometry::toObjectSpace(const Float4& offset) const noexcept
    {
        return zeroW(offset * transposeInverseModelMatrix);
    }

    bool ObjectGeometry::hasImageMaps() const noexcept
    {
        return false;
    }

    bool ObjectGeometry::isFinite() const noexcept
    {
        return true;
    }

    bool ObjectGeometry::isFilled() const noexcept
    {
        return false;
    }

    bool ObjectGeometry::filterNormal(FacetIntersection&) const noexcept
    {
        return false;
    }

    bool ObjectGeometry::smoothPointAt(const FacetIntersection&, SmoothPoint&) const noexcept
    {
        return false;
    }

    UInt_32 ObjectGeometry::getPassIndex() const noexcept
    {
        return passIndex;
    }

    void ObjectGeometry::setPassIndex(const UInt_32 value) noexcept
    {
        passIndex = value;
    }

    void ObjectGeometry::resetModelMatrix() noexcept
    {
        transformInfo = TransformInfo();
        updateModelMatrix();
    }

    void ObjectGeometry::rotate(const Float3& rotationIn) noexcept
    {
        transformInfo.rotation += rotationIn;
        updateModelMatrix();
    }

    void ObjectGeometry::translate(const Float3& translationIn) noexcept
    {
        transformInfo.translation += translationIn;
        updateModelMatrix();
    }

    void ObjectGeometry::scale(const Float3& scaleIn) noexcept
    {
        transformInfo.scale *= scaleIn;
        updateModelMatrix();
    }

    const TransformInfo& ObjectGeometry::getTransform() const noexcept
    {
        return transformInfo;
    }

    void ObjectGeometry::updateModelMatrix() noexcept
    {
        const MFloat4x4 tModelMatrix = transformMatrix(transformInfo);
        this->modelMatrix = tModelMatrix;
        this->transposeInverseModelMatrix = transpose(inverse(tModelMatrix));
        updateBounding();
    }
}
