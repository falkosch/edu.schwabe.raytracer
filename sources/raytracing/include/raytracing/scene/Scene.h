#pragma once

#include "../geometry/partitioning/KDTreeBalancer.h"
#include "../geometry/partitioning/KDTreeTraverser.h"
#include "../shading/SceneShader.h"
#include "SceneObject.h"

#include <span>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class Scene : public SceneShader
    {
    public:
        typedef std::vector<std::unique_ptr<SceneObject>> SceneList;

        Scene();

        Scene(
            std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverser,
            std::unique_ptr<const KDTreeBalancer> treeBalancer
        );

        ~Scene() override;

        const SceneList& getSceneObjects() const;

        SceneList& getSceneObjects();

        void buildSceneGraph() override;

        // Brings the scene graph to the finite objects that moved or changed their forms (other ones, or the same
        // deformed) since it was built or updated last, for a fraction of a build where few of many did.
        void updateSceneGraph(std::span<SceneObject* const> moved);

        void setTreeBalancer(std::unique_ptr<const KDTreeBalancer> balancer);

    protected:
        SceneList sceneObjects;

        std::unique_ptr<const KDTreeBalancer> treeBalancer;
    };
}
