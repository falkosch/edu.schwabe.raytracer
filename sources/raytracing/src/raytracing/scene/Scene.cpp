#include "raytracing/scene/Scene.h"
#include "../../stdafx.h"

#include <logging.h>

#include <algorithm>
#include <iterator>
#include <string>

// disables the generation of a BVH for the scene objects (the scene tree)
// #define DISABLE_BVH

static const auto Log = logging::scope("Scene");

namespace raytracer
{
    Scene::Scene() noexcept = default;

    Scene::Scene(
        std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverserIn,
        std::unique_ptr<const KDTreeBalancer> treeBalancerIn
    ) noexcept
        : SceneShader(std::move(treeTraverserIn)), treeBalancer(std::move(treeBalancerIn))
    {
    }

    Scene::~Scene() = default;

    Scene::SceneList& Scene::getSceneObjects() noexcept
    {
        return sceneObjects;
    }

    const Scene::SceneList& Scene::getSceneObjects() const noexcept
    {
        return sceneObjects;
    }

    bool Scene::samplesImages() const noexcept
    {
        return SceneShader::samplesImages()
            || std::ranges::any_of(sceneObjects, [](const auto& object)
            {
                return object->samplesImages() || object->takesWidth() || object->hasImageMaps();
            });
    }

    void Scene::setTreeBalancer(std::unique_ptr<const KDTreeBalancer> balancer)
    {
        treeBalancer = std::move(balancer);
        buildSceneGraph();
    }

    void Scene::buildSceneGraph()
    {
        clearSceneGraph();
        finiteSceneObjectsAsGeometryNodes.clear();
        infiniteSceneObjectsAsGeometryNodes.clear();
        for (const auto& sceneObject : sceneObjects)
        {
            if (sceneObject->getForm()->isInfinite())
            {
                infiniteSceneObjectsAsGeometryNodes.push_back(sceneObject.get());
            }
            else
            {
                // the form may have changed
                sceneObject->updateBounding();
                finiteSceneObjectsAsGeometryNodes.push_back(sceneObject.get());
            }
        }

#ifndef DISABLE_BVH
        if (treeBalancer && !finiteSceneObjectsAsGeometryNodes.empty())
        {
            Log.info([n = finiteSceneObjectsAsGeometryNodes.size()]
            {
                return "Building culling tree for scene with " + std::to_string(n) + " finite scene objects";
            });
            sceneGraph = std::make_unique<DynamicKDTree>(*treeBalancer, finiteSceneObjectsAsGeometryNodes);
            Log.info([d = sceneGraph->root().depth(), n = sceneGraph->root().nodeCount()]
            {
                return "Tree depth=" + std::to_string(d) + " nodes=" + std::to_string(n);
            });
            Log.info([] { return "done"; });
        }
#endif
    }

    void Scene::updateSceneGraph(const std::span<SceneObject* const> moved) const
    {
        for (auto* const object : moved)
        {
            // the form may have changed
            object->updateBounding();
        }
        // without a graph, rays test every object where it is
        if (sceneGraph)
        {
            PGeometryNodeList finite;
            std::ranges::copy_if(moved, std::back_inserter(finite), [](const SceneObject* const object)
            {
                return !object->getForm()->isInfinite();
            });
            if (!finite.empty())
            {
                sceneGraph->update(finite);
            }
        }
    }
}
