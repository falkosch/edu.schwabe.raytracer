#include "primitives/RayCast.h"

#include <limits>

using namespace vectorization;

namespace primitives
{
  RayCast::RayCast() noexcept : maxDistance(std::numeric_limits<Float>::max()), width(), spread(), insideIds()
  {
  }

  RayCast::RayCast(
    const Ray& ray, const Float4::VectorBoolType& cullingMask, const Size2& originIds, const Float maxDistance
  ) noexcept
    : ray(ray), cullingMask(cullingMask), originIds(originIds), maxDistance(maxDistance), width(), spread(),
      insideIds()
  {
  }

  RayCast
  toObjectSpace(const RayCast& rayCast, const MFloat4x4& transInvModelMatrix, const Float4& objectSpaceOrigin) noexcept
  {
    auto objectSpaceRayCast = RayCast(
      Ray(objectSpaceOrigin, normalize3(rayCast.ray.direction * transInvModelMatrix)), rayCast.cullingMask,
      rayCast.originIds, distance3(objectSpaceOrigin, farPoint(rayCast) * transInvModelMatrix)
    );
    // a branch: few rays have a width, and every object a ray is tested against places it. The area across the ray
    // scales as the volume (the determinant) per the lengths along it, the width by its root: also in an object that is
    // scaled unevenly, where the ray's circle becomes an ellipse as large
    if (hasWidth(rayCast))
    {
      const auto along = length3(zeroW(rayCast.ray.direction) * transInvModelMatrix);
      const auto volume = vectorization::abs(
        dot3(transInvModelMatrix.row0, cross3(transInvModelMatrix.row1, transInvModelMatrix.row2))
      );
      const auto across = vectorization::sqrt(volume / along);
      objectSpaceRayCast.width = rayCast.width * across;
      objectSpaceRayCast.spread = rayCast.spread * (across / along);
    }
    return objectSpaceRayCast;
  }

  RayCast toObjectSpace(const RayCast& rayCast, const MFloat4x4& inverseModelMatrix) noexcept
  {
    return toObjectSpace(rayCast, inverseModelMatrix, rayCast.ray.origin * inverseModelMatrix);
  }

  Float4::VectorBoolType backfaceCulledv(const RayCast& rayCast) noexcept
  {
    return xxxx(rayCast.cullingMask);
  }

  bool backfaceCulled(const RayCast& rayCast) noexcept
  {
    return !!x(backfaceCulledv(rayCast));
  }

  Float4::VectorBoolType frontfaceCulledv(const RayCast& rayCast) noexcept
  {
    return yyyy(rayCast.cullingMask);
  }

  bool frontfaceCulled(const RayCast& rayCast) noexcept
  {
    return !!x(frontfaceCulledv(rayCast));
  }

  Float4::VectorBoolType notCulledv(const RayCast& rayCast) noexcept
  {
    return ~(backfaceCulledv(rayCast) ^ frontfaceCulledv(rayCast));
  }

  bool notCulled(const RayCast& rayCast) noexcept
  {
    return !!x(notCulledv(rayCast));
  }

  Int cullingOrientation(const RayCast& rayCast) noexcept
  {
    if (notCulled(rayCast))
    {
      return Zero<Int>();
    }
    return backfaceCulled(rayCast) ? NegativeOne<Int>() : One<Int>();
  }

  Float4::VectorBoolType cullingOrientationToMask(const Int cullingOrientation) noexcept
  {
    return convert<Float4::VectorBoolType>(
      cullingOrientation < Zero<Float4::BoolType>(), cullingOrientation > Zero<Float4::BoolType>()
    );
  }

  bool insideOf(const RayCast& rayCast, const Size2::ValueType id) noexcept
  {
    return anyTrue(*rayCast.insideIds == Size4(id));
  }

  bool selfOcclusion(const RayCast& rayCast, const Size2::ValueType toCheckId) noexcept
  {
    return y(rayCast.originIds) == toCheckId;
  }

  bool hasWidth(const RayCast& rayCast) noexcept
  {
    return rayCast.width != Zero<Float>() || rayCast.spread != Zero<Float>();
  }

  Float widthAt(const RayCast& rayCast, const Float t) noexcept
  {
    return vectorization::abs(rayCast.width + rayCast.spread * t);
  }

  bool outOfReach(const RayCast& rayCast, const Float t) noexcept
  {
    return anyTrue(outOfReach(rayCast, Float4(t)));
  }

  Float4::VectorBoolType outOfReach(const RayCast& rayCast, const Float4& t) noexcept
  {
    const auto rMaxDistanceV = Float4(rayCast.maxDistance);
    return isNaN(t) | andnot(isNaN(rMaxDistanceV), t >= rMaxDistanceV);
  }

  Float8::VectorBoolType outOfReach(const RayCast& rayCast, const Float8& t) noexcept
  {
    const auto rMaxDistanceV = Float8(rayCast.maxDistance);
    return isNaN(t) | andnot(isNaN(rMaxDistanceV), t >= rMaxDistanceV);
  }

  Float4 farPoint(const RayCast& rayCast) noexcept
  {
    return point(rayCast.ray, rayCast.maxDistance);
  }
}
