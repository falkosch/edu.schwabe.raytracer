#pragma once

#include "SceneSelection.h"
#include "tests/SceneEntry.h"

#include <raytracing.h>
#include <scenemodel.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace raytracerui
{
    using namespace vectorization;

    // The scene the UI shows and edits (on the UI thread): its scene model, where it came from (a scene file or a scene
    // built in code), whether it has unsaved edits, and the selection. Its compiler brings the raytracer's scene to the
    // model, in work enqueued with Raytracer::enqueueWork: each commit enqueues the whole model, so an enqueue that
    // replaces another one loses nothing.
    class SceneSession
    {
    public:
        SceneSession(raytracer::Raytracer& raytracer, raytracer::Scene& scene, raytracer::Resources& resources);

        // Opens a scene of the catalog, a scene file or a scene built in code, and compiles it: right away (before
        // rendering starts) or through the raytracer's work. On a failure (a scene file that doesn't read) the current
        // scene stays and lastError() says why.
        bool open(const SceneEntry& entry, int catalogIndex, bool immediately = false);
        bool openFile(const std::filesystem::path& path, bool immediately = false);

        // Opens the scene again from its file or code, discarding the edits
        bool reload();

        // Saves the scene to its file, or to another one (which becomes its file)
        bool save();
        bool saveAs(const std::filesystem::path& path);

        const scenemodel::SceneModel& model() const;

        // The model to edit: commit() the edits to render them
        scenemodel::SceneModel& edit();

        // Marks the scene edited and compiles the model through the raytracer's work
        void commit();

        bool isDirty() const;
        bool hasFile() const;
        const std::filesystem::path& file() const;

        // The catalog entry the scene came from, -1 for a scene file opened otherwise
        int catalogIndex() const;

        const std::string& lastError() const;

        // What the raytracer's scene knows of the model's objects (faces, bounds), as compiled last
        std::vector<scenemodel::CompiledObjectInfo> objectInfos() const;

        SceneSelection selection{};

        // The selected light, else the last one (what Light mode drags); nullopt without lights
        std::optional<ASizeT> draggedLight() const;

        // The selected object, else the last one (what Object mode drags); nullopt without objects
        std::optional<ASizeT> draggedObject() const;

    private:
        raytracer::Raytracer* raytracer;
        std::shared_ptr<scenemodel::SceneCompiler> compiler;

        scenemodel::SceneModel current{};
        std::filesystem::path path{};
        scenemodel::SceneModel (*generator)(){};
        int entryIndex{-1};
        bool dirty{};
        std::string error{};

        // Takes the model as the scene's and compiles it
        void replace(scenemodel::SceneModel model, bool immediately);
    };
}
