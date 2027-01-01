#pragma once

#include "DiscardPrompt.h"
#include "SceneSession.h"

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace raytracerui
{
    using namespace vectorization;

    // The scene explorer panel (F5): one tree of the scene's camera, background, ambient light, lights and objects,
    // each light and object a node whose properties are its children, as a table of two columns (the labels, the
    // values). It edits them all (lights, objects with their forms, placements and materials down to the channels),
    // adds, duplicates and deletes lights and objects, selects what Light and Object mode drag (a click on a node's
    // label selects and opens it, its arrow opens and closes it), and opens, reloads and saves scene files. Open asks
    // before it drops edits that aren't saved (DiscardPrompt); Reload names it.
    class SceneExplorer
    {
    public:
        // The view the UI shows: its camera's view matrix and vertical field of view in degrees, and a thermal camera's
        // coldest and warmest temperature that its palette shows, in degrees Celsius
        struct View
        {
            MFloat4x4 matrix;
            Float fieldOfView{};
            std::optional<Float2> temperatures{};
            // the image's width per its height, and whether the window waits for the click that sets the lens's focus
            Float aspect{One<Float>()};
            bool pickingFocus{};
        };

        // What drawing the panel changed: the scene (committed: render it), the scene's camera (move the view to it),
        // its sensor (render with it) and how its images show (show the last one again)
        struct Changes
        {
            bool scene{};
            bool camera{};
            bool sensor{};
            bool display{};
            // the camera's lens (render the view through it), and whether the next click in the view is to set its
            // focus
            bool lens{};
            bool pickFocus{};
        };

        // The window that owns the file dialogs
        explicit SceneExplorer(HWND owner) noexcept;

        // Draws the panel. New lights and objects go to the middle of the view, at the scene camera's look-at distance.
        Changes draw(SceneSession& session, bool& open, const View& view);

    private:
        HWND owner;

        // The files of data/meshes, data/textures, data/gobos and data/ies, without their extension, listed when first
        // drawn
        std::vector<std::string> meshes;
        std::vector<std::string> textures;
        std::vector<std::string> gobos;
        std::vector<std::string> profiles;
        bool listed{};
        // Asks before Open drops the scene's edits
        DiscardPrompt discard;

        // The selection the tree shows: one made elsewhere (added, duplicated, deleted) opens its node, scrolled to
        SceneSelection shownSelection{};

        // The scene camera's sensor: the materials' rows show what it sees of them
        raytracer::spectral::Sensor sensor{};

        void listFiles();

        bool drawFileButtons(SceneSession& session);
        bool drawEditButtons(SceneSession& session, const View& view) const;
        Changes drawEnvironment(SceneSession& session, const View& view, bool reveal);
        bool drawLights(SceneSession& session, bool reveal);
        bool drawObjects(SceneSession& session, bool reveal);

        // The row of a light's or object's node; true where it is open (its children follow, then TreePop)
        bool itemNode(
            SceneSession& session, const SceneSelection& item, const std::string& label, const std::string& help,
            bool reveal
        );

        bool drawLight(SceneSession& session, ASizeT index) const;
        bool drawObject(SceneSession& session, ASizeT index) const;

        // What a form is for: which kinds it may be of, and whether its materials count
        enum class FormUse
        {
            Object,
            Light,
            Fog,
            Plant
        };

        // Takes the bark and the leaves of a kind of tree that was picked (its form is taken already)
        using TakePlant = std::function<void(const scenemodel::PlantModel&)>;

        // A form's kind, proportions and bounds; around is the object's material, which a CSG operand's own starts
        // from, objects are the scene's, which a landscape's clearings may lie around (null: not this form's)
        bool drawForm(
            scenemodel::FormModel& form, FormUse use, const scenemodel::CompiledObjectInfo& info,
            const scenemodel::MaterialModel& around, const std::vector<scenemodel::ObjectModel>* objects = nullptr,
            const TakePlant& takePlant = nullptr, const scenemodel::PlantsModel* plants = nullptr,
            const scenemodel::StormModel* storm = nullptr
        ) const;

        // The materials of a mesh's file, each as described there or replaced by one of the scene's; a tree's parts'
        bool drawMeshMaterials(
            const scenemodel::FormModel& form, std::vector<scenemodel::MeshMaterialModel>& replacements,
            const std::vector<scenemodel::MeshMaterialModel>& described,
            const std::vector<scenemodel::MeshMapsInfo>& maps
        ) const;

        // The kinds of plants on a landscape and the storm that went over them; info: what came of it
        bool drawPlants(
            std::vector<scenemodel::PlantsModel>& plants, scenemodel::StormModel& storm,
            const scenemodel::LandscapeModel& landscape,
            const std::optional<scenemodel::CompiledLandscapeInfo>& info
        ) const;
        bool drawPlantRows(
            scenemodel::PlantsModel& model, const scenemodel::StormModel& storm,
            const scenemodel::CompiledPlantsInfo& info
        ) const;

        bool drawMaterial(scenemodel::MaterialModel& material) const;

        // The material's colour beyond the visible, on the sides that the camera's sensor sees (no rows for the eye)
        bool drawBeyondVisible(scenemodel::MaterialModel& material) const;

        // How the material emits, reflects and passes heat, and an object's temperature with its pattern (rows for a
        // thermal camera alone)
        bool drawMaterialHeat(scenemodel::MaterialModel& material) const;
        bool drawTemperature(scenemodel::TemperatureModel& temperature) const;

        // The temperature of the parts that a CSG operand's or a mesh's material covers, where it isn't the object's
        bool drawPartTemperature(scenemodel::MaterialModel& material) const;

        // The air, the sky, the wind and the light's power, for a thermal camera
        static bool drawHeat(scenemodel::HeatModel& heat, const scenemodel::BackgroundModel& background);

        // A material channel's editor; a scalar channel (the roughness) edits its constants as one value
        bool drawChannel(scenemodel::ChannelModel& channel, bool scalar) const;
    };
}
