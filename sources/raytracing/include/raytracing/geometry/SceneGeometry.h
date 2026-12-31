#pragma once

#include "SceneIntersection.h"
#include "partitioning/DynamicKDTree.h"
#include "partitioning/KDTreeTraverser.h"

#include <memory>
#include <vector>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  class SceneGeometry : public Intersectable<RayCast, SceneIntersection>,
                        protected GeometryNodesTraverser<SceneIntersection> {
  public:
    SceneGeometry() noexcept;

    explicit SceneGeometry(std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverser) noexcept;

    ~SceneGeometry() override;

    void clearSceneGraph() noexcept;

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const SceneIntersection *originIntersection, SceneIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const SceneIntersection *originIntersection, SceneIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] const KDTreeRoot *getSceneGraph() const noexcept;

    // The objects that have bounds, as the scene graph was built from them
    [[nodiscard]] GeometryNodeSpan getFiniteObjects() const noexcept;

    // and those without: planes
    [[nodiscard]] GeometryNodeSpan getInfiniteObjects() const noexcept;

    virtual void buildSceneGraph() = 0;

  protected:
    std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverser;

    std::unique_ptr<DynamicKDTree> sceneGraph;

    PGeometryNodeList finiteSceneObjectsAsGeometryNodes;

    PGeometryNodeList infiniteSceneObjectsAsGeometryNodes;

    [[nodiscard]] Float findNearestIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const SceneIntersection *originIntersection,
        SceneIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        GeometryNodeSpan geometryNodes, const RayCast &rayCast, const SceneIntersection *originIntersection,
        SceneIntersection &intersectionOut
    ) const noexcept override;
  };
}
