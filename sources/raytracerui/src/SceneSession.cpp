#include "SceneSession.h"
#include "stdafx.h"

#include "create_balancer.h"

#include <logging.h>

#include <algorithm>
#include <mutex>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    struct SceneSession::Worker
    {
        Scene* scene;
        Resources* resources;

        // The balancers of the scene as main.cpp builds it (Scene) and of the meshes as Resources loads them
        TreeBalancerChoice sceneBalancer{};
        TreeBalancerChoice meshBalancer{6, 5};

        scenemodel::SceneCompiler compiler;

        mutable std::mutex mutex;
        SceneStatistics statistics{};
        ASizeT layout{};
        // the scene the resources were told of last (SceneSession::generation)
        ASizeT generation{};

        Worker(Scene& sceneIn, Resources& resourcesIn)
            : scene(&sceneIn), resources(&resourcesIn), compiler(sceneIn, resourcesIn)
        {
        }

        // On the render thread, or before rendering starts
        void run(std::shared_ptr<const scenemodel::SceneModel> model, const ASizeT modelLayout,
                 const ASizeT modelGeneration, const TreeBalancerChoice& sceneChoice,
                 const TreeBalancerChoice& meshChoice, const bool quick = false)
        {
            // another scene, or this one reloaded: the resources let go of what the scene before the last one used
            // alone, and try the files that didn't load again
            if (modelGeneration != generation)
            {
                resources->beginScene();
                generation = modelGeneration;
            }
            // before the model: the meshes it loads get the balancer right away
            if (meshChoice != meshBalancer)
            {
                resources->setMeshTreeBalancer([meshChoice] { return createBalancer(meshChoice); });
                meshBalancer = meshChoice;
            }
            // the compiler keeps this model: no further copy
            compiler.apply(std::move(model), quick);
            if (sceneChoice != sceneBalancer)
            {
                scene->setTreeBalancer(createBalancer(sceneChoice));
                sceneBalancer = sceneChoice;
            }
            publish(modelLayout);
        }

        void publish(const ASizeT modelLayout)
        {
            SceneStatistics counted;
            counted.objects = scene->getSceneObjects().size();
            counted.lights = scene->getLights().size();
            for (const auto& object : scene->getSceneObjects())
            {
                if (const auto* form = object->getForm())
                {
                    counted.faces += form->getFaceCount();
                }
            }
            if (const auto* graph = scene->getSceneGraph())
            {
                counted.treeNodes = graph->nodeCount();
                counted.treeDepth = graph->depth();
            }
            std::lock_guard lock(mutex);
            statistics = counted;
            layout = modelLayout;
        }
    };

    SceneSession::SceneSession(Scene& scene, Resources& resources, WorkQueue enqueueIn)
        : worker(std::make_shared<Worker>(scene, resources)), enqueue(std::move(enqueueIn))
    {
    }

    bool SceneSession::open(const SceneEntry& entry, const int catalogIndex, const bool immediately)
    {
        if (entry.generate)
        {
            path.clear();
            generator = entry.generate;
            entryIndex = catalogIndex;
            replace(entry.generate(), immediately);
            return true;
        }
        if (!openFile(entry.file, immediately))
        {
            return false;
        }
        entryIndex = catalogIndex;
        return true;
    }

    bool SceneSession::openFile(const std::filesystem::path& file, const bool immediately)
    {
        auto loaded = scenemodel::loadSceneFile(file);
        if (!loaded)
        {
            error = loaded.error();
            Log.error([message = error] { return message; });
            return false;
        }
        path = file;
        generator = nullptr;
        entryIndex = -1;
        replace(std::move(*loaded), immediately);
        return true;
    }

    bool SceneSession::reload()
    {
        if (generator)
        {
            replace(generator(), false);
            return true;
        }
        if (path.empty())
        {
            return false;
        }
        const auto index = entryIndex;
        if (!openFile(path))
        {
            return false;
        }
        entryIndex = index;
        return true;
    }

    bool SceneSession::save()
    {
        return hasFile() && saveAs(path);
    }

    bool SceneSession::saveAs(const std::filesystem::path& file)
    {
        if (const auto saved = scenemodel::saveSceneFile(file, current); !saved)
        {
            error = saved.error();
            Log.error([message = error] { return message; });
            return false;
        }
        Log.info([name = file.generic_string()] { return "Saved the scene to " + name; });
        if (file != path)
        {
            // the scene now lives in that file, whatever it came from
            path = file;
            generator = nullptr;
            entryIndex = -1;
        }
        dirty = false;
        error.clear();
        return true;
    }

    const scenemodel::SceneModel& SceneSession::model() const noexcept
    {
        return current;
    }

    scenemodel::SceneModel& SceneSession::edit() noexcept
    {
        return current;
    }

    void SceneSession::commit(const bool dragged)
    {
        dirty = true;
        submit(dragged && scenemodel::SceneCompiler::hasQuickForms(current));
    }

    bool SceneSession::settle()
    {
        if (!rough)
        {
            return false;
        }
        submit();
        return true;
    }

    void SceneSession::markEdited() noexcept
    {
        dirty = true;
    }

    bool SceneSession::isDirty() const noexcept
    {
        return dirty;
    }

    bool SceneSession::hasFile() const noexcept
    {
        return !path.empty();
    }

    const std::filesystem::path& SceneSession::file() const noexcept
    {
        return path;
    }

    int SceneSession::catalogIndex() const noexcept
    {
        return entryIndex;
    }

    const std::string& SceneSession::lastError() const noexcept
    {
        return error;
    }

    ASizeT SceneSession::generation() const noexcept
    {
        return scenes;
    }

    ASizeT SceneSession::layout() const noexcept
    {
        return layouts;
    }

    ASizeT SceneSession::compiledLayout() const
    {
        std::lock_guard lock(worker->mutex);
        return worker->layout;
    }

    std::vector<scenemodel::CompiledObjectInfo> SceneSession::objectInfos() const
    {
        return worker->compiler.objectInfos();
    }

    std::vector<std::optional<primitives::AxisAlignedBoundingBox>> SceneSession::objectBounds() const
    {
        return worker->compiler.objectBounds();
    }

    scenemodel::CompiledObjectInfo SceneSession::objectInfo(const ASizeT index) const
    {
        return worker->compiler.objectInfo(index);
    }

    std::vector<scenemodel::CompiledObjectInfo> SceneSession::lightInfos() const
    {
        return worker->compiler.lightInfos();
    }

    scenemodel::CompiledObjectInfo SceneSession::lightInfo(const ASizeT index) const
    {
        return worker->compiler.lightInfo(index);
    }

    std::vector<scenemodel::CompiledObjectInfo> SceneSession::fogInfos() const
    {
        return worker->compiler.fogInfos();
    }

    scenemodel::CompiledObjectInfo SceneSession::fogInfo(const ASizeT index) const
    {
        return worker->compiler.fogInfo(index);
    }

    Float SceneSession::environmentLight() const
    {
        return worker->compiler.environmentLight();
    }

    Float SceneSession::starLight() const
    {
        return worker->compiler.starLight();
    }

    Float SceneSession::throughClouds() const
    {
        return worker->compiler.throughClouds();
    }

    Float SceneSession::ambientLight() const
    {
        return worker->compiler.ambientLight();
    }

    SceneStatistics SceneSession::statistics() const
    {
        std::lock_guard lock(worker->mutex);
        return worker->statistics;
    }

    const TreeBalancerChoice& SceneSession::sceneBalancer() const noexcept
    {
        return sceneTreeBalancer;
    }

    const TreeBalancerChoice& SceneSession::meshBalancer() const noexcept
    {
        return meshTreeBalancer;
    }

    void SceneSession::setTreeBalancers(const TreeBalancerChoice& scene, const TreeBalancerChoice& mesh)
    {
        sceneTreeBalancer = scene;
        meshTreeBalancer = mesh;
        submit();
    }

    void SceneSession::addLight(scenemodel::LightModel light)
    {
        current.lights.push_back(std::move(light));
        selection = {SelectionKind::Light, current.lights.size() - One<ASizeT>()};
        ++layouts;
        commit();
    }

    void SceneSession::addObject(scenemodel::ObjectModel object)
    {
        current.objects.push_back(std::move(object));
        selection = {SelectionKind::Object, current.objects.size() - One<ASizeT>()};
        ++layouts;
        commit();
    }

    bool SceneSession::duplicateSelection()
    {
        if (!hasSelection())
        {
            return false;
        }
        const auto copyOf = [](auto item)
        {
            if (!item.name.empty())
            {
                item.name += " copy";
            }
            return item;
        };
        const auto duplicateIn = [this, &copyOf](auto& items)
        {
            const auto at = selection.index + One<ASizeT>();
            items.insert(items.begin() + static_cast<std::ptrdiff_t>(at), copyOf(items[selection.index]));
            selection.index = at;
        };
        switch (selection.kind)
        {
        case SelectionKind::Portal:
            // a portal or a fog numbers no light or object anew: the layout stays
            duplicateIn(current.background.portals);
            break;
        case SelectionKind::Fog:
            duplicateIn(current.fogs);
            break;
        case SelectionKind::Light:
            duplicateIn(current.lights);
            ++layouts;
            break;
        case SelectionKind::Object:
        case SelectionKind::None:
        default:
            duplicateIn(current.objects);
            ++layouts;
            break;
        }
        commit();
        return true;
    }

    bool SceneSession::removeSelection()
    {
        if (!hasSelection())
        {
            return false;
        }
        const auto removeFrom = [this](auto& items)
        {
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(selection.index));
            if (items.empty())
            {
                selection = {};
                return;
            }
            selection.index = std::min(selection.index, items.size() - One<ASizeT>());
        };
        switch (selection.kind)
        {
        case SelectionKind::Portal:
            removeFrom(current.background.portals);
            break;
        case SelectionKind::Fog:
            removeFrom(current.fogs);
            break;
        case SelectionKind::Light:
            removeFrom(current.lights);
            ++layouts;
            break;
        case SelectionKind::Object:
        case SelectionKind::None:
        default:
            removeFrom(current.objects);
            ++layouts;
            break;
        }
        commit();
        return true;
    }

    std::optional<ASizeT> SceneSession::draggedLight() const noexcept
    {
        if (selection.kind == SelectionKind::Light && selection.index < current.lights.size())
        {
            return selection.index;
        }
        if (current.lights.empty())
        {
            return std::nullopt;
        }
        return current.lights.size() - One<ASizeT>();
    }

    std::optional<ASizeT> SceneSession::draggedObject() const noexcept
    {
        if (selection.kind == SelectionKind::Object && selection.index < current.objects.size())
        {
            return selection.index;
        }
        if (current.objects.empty())
        {
            return std::nullopt;
        }
        return current.objects.size() - One<ASizeT>();
    }

    void SceneSession::replace(scenemodel::SceneModel model, const bool immediately)
    {
        current = std::move(model);
        dirty = false;
        error.clear();
        selection = {};
        ++scenes;
        ++layouts;
        if (immediately)
        {
            rough = false;
            worker->run(
                std::make_shared<const scenemodel::SceneModel>(current), layouts, scenes, sceneTreeBalancer,
                meshTreeBalancer
            );
            return;
        }
        submit();
    }

    void SceneSession::submit(const bool quick)
    {
        rough = quick;
        enqueue([workerShared = worker, model = std::make_shared<const scenemodel::SceneModel>(current),
                    modelLayout = layouts, modelGeneration = scenes, scene = sceneTreeBalancer,
                    mesh = meshTreeBalancer, quick]
        {
            workerShared->run(model, modelLayout, modelGeneration, scene, mesh, quick);
        });
    }

    bool SceneSession::hasSelection() const noexcept
    {
        return (selection.kind == SelectionKind::Light && selection.index < current.lights.size())
            || (selection.kind == SelectionKind::Object && selection.index < current.objects.size())
            || (selection.kind == SelectionKind::Portal && selection.index < current.background.portals.size())
            || (selection.kind == SelectionKind::Fog && selection.index < current.fogs.size());
    }

    std::optional<ASizeT> SceneSession::draggedPortal() const noexcept
    {
        if (selection.kind == SelectionKind::Portal && selection.index < current.background.portals.size())
        {
            return selection.index;
        }
        return std::nullopt;
    }

    std::optional<ASizeT> SceneSession::draggedFog() const noexcept
    {
        if (selection.kind == SelectionKind::Fog && selection.index < current.fogs.size())
        {
            return selection.index;
        }
        return std::nullopt;
    }
}
