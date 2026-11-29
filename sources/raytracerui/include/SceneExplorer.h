#pragma once

#include "SceneSession.h"

#include <windows.h>

namespace raytracerui
{
    using namespace vectorization;

    // The scene explorer panel (F5): the scene's lights and objects, its background and ambient light; it edits the
    // lights (place, colour, brightness, size), the ambient light and a background colour, shows the objects, selects
    // what Light and Object mode drag, and opens, reloads and saves scene files.
    class SceneExplorer
    {
    public:
        // The window that owns the file dialogs
        explicit SceneExplorer(HWND owner);

        // Draws the panel; true where it changed the scene (committed: render it)
        bool draw(SceneSession& session, bool& open);

    private:
        HWND owner;

        bool drawFileButtons(SceneSession& session) const;
        bool drawEnvironment(SceneSession& session) const;
        static void drawLightList(SceneSession& session);
        static void drawObjectList(SceneSession& session);
        static bool drawLight(SceneSession& session, ASizeT index);
        static void drawObject(const SceneSession& session, ASizeT index);
    };
}
