#include "SceneSession.h"
#include "stdafx.h"

#include <logging.h>

static const auto Log = logging::scope("UI");

namespace raytracerui
{
    SceneSession::SceneSession(Raytracer& raytracerIn, Scene& scene, Resources& resources)
        : raytracer(&raytracerIn), compiler(std::make_shared<scenemodel::SceneCompiler>(scene, resources))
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

    const scenemodel::SceneModel& SceneSession::model() const
    {
        return current;
    }

    scenemodel::SceneModel& SceneSession::edit()
    {
        return current;
    }

    void SceneSession::commit()
    {
        dirty = true;
        raytracer->enqueueWork([compilerShared = compiler, model = std::make_shared<const scenemodel::SceneModel>(current)]
        {
            compilerShared->apply(*model);
        });
    }

    bool SceneSession::isDirty() const
    {
        return dirty;
    }

    bool SceneSession::hasFile() const
    {
        return !path.empty();
    }

    const std::filesystem::path& SceneSession::file() const
    {
        return path;
    }

    int SceneSession::catalogIndex() const
    {
        return entryIndex;
    }

    const std::string& SceneSession::lastError() const
    {
        return error;
    }

    std::vector<scenemodel::CompiledObjectInfo> SceneSession::objectInfos() const
    {
        return compiler->objectInfos();
    }

    std::optional<ASizeT> SceneSession::draggedLight() const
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

    std::optional<ASizeT> SceneSession::draggedObject() const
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
        if (immediately)
        {
            compiler->apply(current);
            return;
        }
        raytracer->enqueueWork([compilerShared = compiler, scene = std::make_shared<const scenemodel::SceneModel>(current)]
        {
            compilerShared->apply(*scene);
        });
    }
}
