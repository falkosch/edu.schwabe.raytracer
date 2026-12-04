#include "raytracing/geometry/partitioning/KDTreeBounding.h"
#include "../../../stdafx.h"

namespace raytracer {
  namespace {
    // from how much geometry on the threads are worth starting
    constexpr int ParallelSize = 4096;
  }

  void KDTreeBounding::split(
      const KDTreePlane &splitter, const AxisAlignedBoundingBox &toSplit, AxisAlignedBoundingBox &leftBounding,
      AxisAlignedBoundingBox &rightBounding
  ) noexcept {
    leftBounding = AxisAlignedBoundingBox(toSplit.minimum, splitter.splitMax(toSplit.minimum, toSplit.maximum));
    rightBounding = AxisAlignedBoundingBox(splitter.splitMin(toSplit.minimum, toSplit.maximum), toSplit.maximum);
  }

  const AxisAlignedBoundingBox
  KDTreeBounding::findMinimumBoundingOfGeometry(const PGeometryNodeList &geometry) noexcept {
    const int geometrySize = static_cast<int>(geometry.size());
    auto bounding = AxisAlignedBoundingBox();

#pragma omp parallel if (geometrySize >= ParallelSize)
    {
      auto t = AxisAlignedBoundingBox();

#pragma omp for nowait
      for (int i = Zero<int>(); i < geometrySize; ++i) {
        t = geometry[i]->includeInBounding(t);
      }

#pragma omp critical(mergeBounding)
      { bounding = extendBy(t, bounding); }
    }

    return bounding;
  }
}
