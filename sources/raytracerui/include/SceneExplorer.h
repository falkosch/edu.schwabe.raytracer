#pragma once

#include "SceneSession.h"

#include <windows.h>

#include <string>
#include <vector>

namespace raytracerui
{
    using namespace vectorization;

    // The scene explorer panel (F5): one tree of the scene's camera, background, ambient light, lights and objects,
    // each light and object a node whose properties are its children, as a table of two columns (the labels, the
    // values). It edits them all (lights, objects with their forms, placements and materials down to the channels),
    // adds, duplicates and deletes lights and objects, selects what Light and Object mode drag (a click on a node's
    // label selects and opens it, its arrow opens and closes it), and opens, reloads and saves scene files.
    class SceneExplorer
    {
    public:
        // The view the UI shows: its camera's view matrix and vertical field of view in degrees
        struct View
        {
            MFloat4x4 matrix;
            Float fieldOfView{};
        };

        // What drawing the panel changed: the scene (committed: render it), the scene's camera (move the view to it)
        struct Changes
        {
            bool scene{};
            bool camera{};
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

        // The selection the tree shows: one made elsewhere (added, duplicated, deleted) opens its node, scrolled to
        SceneSelection shownSelection{};

        void listFiles();

        bool drawFileButtons(SceneSession& session) const;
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
            Fog
        };

        // A form's kind, proportions and bounds; around is the object's material, which a CSG operand's own starts from
        bool drawForm(
            scenemodel::FormModel& form, FormUse use, const scenemodel::CompiledObjectInfo& info,
            const scenemodel::MaterialModel& around
        ) const;

        bool drawMaterial(scenemodel::MaterialModel& material) const;

        // A material channel's editor; a scalar channel (the roughness) edits its constants as one value
        bool drawChannel(scenemodel::ChannelModel& channel, bool scalar) const;
    };
}
