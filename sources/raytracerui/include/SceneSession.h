#pragma once

#include "SceneSelection.h"
#include "SceneStatistics.h"
#include "TreeBalancerChoice.h"
#include "tests/SceneEntry.h"

#include <raytracing.h>
#include <scenemodel.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace raytracerui
{
    using namespace vectorization;

    // The scene the UI shows and edits (on the UI thread): its scene model, where it came from (a scene file or a scene
    // built in code), whether it has unsaved edits, the selection, and the KD-tree balancers. Its compiler brings the
    // raytracer's scene to the model, in work handed to the render thread: each hand-over carries the whole model and
    // the balancers, so one that replaces another one before it ran loses nothing.
    class SceneSession
    {
    public:
        // Hands work to the thread that renders the scene, to run where nothing renders it (Raytracer::enqueueWork); a
        // later hand-over may replace work that hasn't run yet
        using WorkQueue = std::function<void(std::function<void()>)>;

        SceneSession(raytracer::Scene& scene, raytracer::Resources& resources, WorkQueue enqueue);

        // Opens a scene of the catalog, a scene file or a scene built in code, and compiles it: right away (before
        // rendering starts) or through the work queue. On a failure (a scene file that doesn't read) the current scene
        // stays and lastError() says why.
        bool open(const SceneEntry& entry, int catalogIndex, bool immediately = false);
        bool openFile(const std::filesystem::path& file, bool immediately = false);

        // Opens the scene again from its file or code, discarding the edits
        bool reload();

        // Saves the scene to its file, or to another one (which becomes its file)
        bool save();
        bool saveAs(const std::filesystem::path& file);

        [[nodiscard]] const scenemodel::SceneModel& model() const noexcept;

        // The model to edit: commit() the edits to render them
        [[nodiscard]] scenemodel::SceneModel& edit() noexcept;

        // Marks the scene edited and compiles the model through the work queue. dragged: more edits follow while the
        // mouse is down, so quickly (SceneCompiler::apply); settle() once it is up
        void commit(bool dragged = false);

        // Compiles the model in full where it was compiled quickly last; whether it did, so that it wants a render
        bool settle();

        // Marks the scene edited without compiling the model: for edits the raytracer's scene doesn't show (notes);
        // the next commit carries them
        void markEdited() noexcept;

        [[nodiscard]] bool isDirty() const noexcept;
        [[nodiscard]] bool hasFile() const noexcept;
        [[nodiscard]] const std::filesystem::path& file() const noexcept;

        // The catalog entry the scene came from, -1 for a scene file opened otherwise
        [[nodiscard]] int catalogIndex() const noexcept;

        [[nodiscard]] const std::string& lastError() const noexcept;

        // Counts the scenes opened and reloaded: where it changes, the UI moves the view to the model's camera
        [[nodiscard]] ASizeT generation() const noexcept;

        // Counts the edits that number the model's lights or objects anew (scenes opened and reloaded, lights and
        // objects added, duplicated and removed): an image rendered from another layout names other ones by its pass
        // indices (scenemodel::pass_index.h)
        [[nodiscard]] ASizeT layout() const noexcept;

        // The layout of the model compiled last (the one the image rendered next shows); any thread
        [[nodiscard]] ASizeT compiledLayout() const;

        // What the raytracer's scene knows of the model's objects (faces, bounds, a mesh's KD-tree), as compiled last;
        // any thread
        [[nodiscard]] std::vector<scenemodel::CompiledObjectInfo> objectInfos() const;
        [[nodiscard]] scenemodel::CompiledObjectInfo objectInfo(ASizeT index) const;
        // Their bounds alone (none for planes and what wasn't compiled); any thread
        [[nodiscard]] std::vector<std::optional<primitives::AxisAlignedBoundingBox>> objectBounds() const;

        // The same of the glowing objects of the model's lights (none for point and directional lights); any thread
        [[nodiscard]] std::vector<scenemodel::CompiledObjectInfo> lightInfos() const;
        [[nodiscard]] scenemodel::CompiledObjectInfo lightInfo(ASizeT index) const;

        // The bounds of the model's fogs, as compiled last (infinite where they have none); any thread
        [[nodiscard]] std::vector<scenemodel::CompiledObjectInfo> fogInfos() const;
        [[nodiscard]] scenemodel::CompiledObjectInfo fogInfo(ASizeT index) const;

        // How bright the environment background lights a white surface facing up, without shadows, as compiled last (0
        // without an environment); any thread
        [[nodiscard]] Float environmentLight() const;

        // How bright the sky's stars light a white surface among them, without air and shadows, as compiled last (0
        // without stars); any thread
        [[nodiscard]] Float starLight() const;

        // The share of the first sun's light that the sky's clouds let through (SceneCompiler::throughClouds)
        [[nodiscard]] Float throughClouds() const;

        // How bright the ambient light lights a white surface, as compiled last (what it takes of the background where
        // it follows that); any thread
        [[nodiscard]] Float ambientLight() const;

        // The raytracer's scene in numbers, as compiled last; any thread
        [[nodiscard]] SceneStatistics statistics() const;

        // The KD-tree balancers of the scene and of its meshes; set, they apply with the model through the work queue
        [[nodiscard]] const TreeBalancerChoice& sceneBalancer() const noexcept;
        [[nodiscard]] const TreeBalancerChoice& meshBalancer() const noexcept;
        void setTreeBalancers(const TreeBalancerChoice& scene, const TreeBalancerChoice& mesh);

        // Adds the light or object to the model, selects and commits it
        void addLight(scenemodel::LightModel light);
        void addObject(scenemodel::ObjectModel object);

        // Puts a copy of the selected light, object, portal or fog (named "<name> copy") after it, selects and commits
        // it; false without a selection
        bool duplicateSelection();

        // Removes what is selected and commits; the selection moves on to the one after it (before it at the end of
        // the list). False without a selection.
        bool removeSelection();

        SceneSelection selection{};

        // Whether the selection names a light, object, portal or fog of the model
        [[nodiscard]] bool hasSelection() const noexcept;

        // The selected light, else the last one (what Light mode drags); nullopt without lights
        [[nodiscard]] std::optional<ASizeT> draggedLight() const noexcept;

        // The selected portal (which Light mode drags in place of a light); nullopt where the selection is none
        [[nodiscard]] std::optional<ASizeT> draggedPortal() const noexcept;

        // The selected fog (which Object mode drags in place of an object); nullopt where the selection is none
        [[nodiscard]] std::optional<ASizeT> draggedFog() const noexcept;

        // The selected object, else the last one (what Object mode drags); nullopt without objects
        [[nodiscard]] std::optional<ASizeT> draggedObject() const noexcept;

    private:
        // What the work on the render thread owns: the compiler, the balancers it applied and the statistics
        struct Worker;

        std::shared_ptr<Worker> worker;
        WorkQueue enqueue;

        scenemodel::SceneModel current{};
        std::filesystem::path path{};
        scenemodel::SceneModel (*generator)(){};
        int entryIndex{-1};
        bool dirty{};
        std::string error{};
        ASizeT scenes{};
        ASizeT layouts{};
        TreeBalancerChoice sceneTreeBalancer{};
        TreeBalancerChoice meshTreeBalancer{6, 5};

        // Takes the model as the scene's and compiles it
        void replace(scenemodel::SceneModel model, bool immediately);

        // Whether the last model was handed over to be compiled quickly, and would be another one in full
        bool rough{};

        // Hands the model and the balancers to the work queue
        void submit(bool quick = false);
    };
}
