#include "raytracing/geometry/SceneGeometry.h"
#include "../../stdafx.h"

namespace raytracer {
  SceneGeometry::SceneGeometry() noexcept
      : treeTraverser(), sceneGraph(), finiteSceneObjectsAsGeometryNodes(), infiniteSceneObjectsAsGeometryNodes() {
  }

  SceneGeometry::SceneGeometry(std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverserIn) noexcept
      : treeTraverser(std::move(treeTraverserIn)), sceneGraph(), finiteSceneObjectsAsGeometryNodes(),
        infiniteSceneObjectsAsGeometryNodes() {
  }

  SceneGeometry::~SceneGeometry() = default;

  const KDTreeRoot *SceneGeometry::getSceneGraph() const noexcept {
    return sceneGraph ? &sceneGraph->root() : nullptr;
  }

  void SceneGeometry::clearSceneGraph() noexcept {
    sceneGraph.reset();
  }

  Float SceneGeometry::findNearestIntersection(
      const RayCast &r, const SceneIntersection *const originIntersection, SceneIntersection &intersectionOut
  ) const noexcept {
    if (outOfReach(r, Zero<Float>())) {
      return r.maxDistance;
    }

    RayCast tr = r;
    if (sceneGraph && treeTraverser) {
      tr.maxDistance =
          treeTraverser->findNearestIntersection(*this, sceneGraph->root(), tr, originIntersection, intersectionOut);
    } else {
      tr.maxDistance =
          findNearestIntersection(finiteSceneObjectsAsGeometryNodes, tr, originIntersection, intersectionOut);
    }

    return findNearestIntersection(infiniteSceneObjectsAsGeometryNodes, tr, originIntersection, intersectionOut);
  }

  Float SceneGeometry::findAnyIntersection(
      const RayCast &r, const SceneIntersection *const originIntersection, SceneIntersection &intersectionOut
  ) const noexcept {
    if (outOfReach(r, Zero<Float>())) {
      return r.maxDistance;
    }

    Float d;
    if (sceneGraph && treeTraverser) {
      d = treeTraverser->findAnyIntersection(*this, sceneGraph->root(), r, originIntersection, intersectionOut);
    } else {
      d = findAnyIntersection(finiteSceneObjectsAsGeometryNodes, r, originIntersection, intersectionOut);
    }

    if (outOfReach(r, d)) {
      return findAnyIntersection(infiniteSceneObjectsAsGeometryNodes, r, originIntersection, intersectionOut);
    }

    return d;
  }

  void transformIntersection(
      const RayCast &rayCast, const ObjectGeometry *const objectGeometry, SceneIntersection &intersectionOut
  ) noexcept {
    const Float4 NdotI = dotv(intersectionOut.smoothedNormal, rayCast.ray.direction);
    intersectionOut.smoothedNdotI = NdotI;
    intersectionOut.reflectedDirection = reflect(rayCast.ray.direction, intersectionOut.smoothedNormal, NdotI);
    intersectionOut.object = objectGeometry;
  }

  Float SceneGeometry::findNearestIntersection(
      const GeometryNodeSpan geometryNodes, const RayCast &r, const SceneIntersection *const originIntersection,
      SceneIntersection &intersectionOut
  ) const noexcept {
    // iterate through all SceneObjects
    RayCast tr = r;

    for (auto geometryNode : geometryNodes) {
      const auto objectGeometry = dynamic_cast<const ObjectGeometry *const>(geometryNode);

      // check for intersections
      const Float t = objectGeometry->findNearestIntersection(tr, originIntersection, intersectionOut);
      if (outOfReach(tr, t))
        continue;

      tr.maxDistance = t;
      transformIntersection(tr, objectGeometry, intersectionOut);
    }

    return tr.maxDistance;
  }

  Float SceneGeometry::findAnyIntersection(
      const GeometryNodeSpan geometryNodes, const RayCast &r, const SceneIntersection *const originIntersection,
      SceneIntersection &intersectionOut
  ) const noexcept {
    // iterate through all SceneObjects
    for (auto geometryNode : geometryNodes) {
      const auto objectGeometry = dynamic_cast<const ObjectGeometry *const>(geometryNode);

      // check for intersections
      const Float t = objectGeometry->findAnyIntersection(r, originIntersection, intersectionOut);
      if (outOfReach(r, t))
        continue;

      transformIntersection(r, objectGeometry, intersectionOut);
      return t;
    }
    return r.maxDistance;
  }
}
