#pragma once

#include "InteractionMode.h"
#include "SceneSelection.h"
#include "SceneSession.h"
#include "ScreenProjection.h"

struct ImDrawList;

namespace raytracerui
{
    // Draws the edges of the boxes (selectionBox) of the mode's objects (Object mode) or lights (Light mode) over the
    // image: every one faintly (the nearest first, as many as the draw list takes; point lights and directional lights'
    // anchors don't show in the image otherwise), the hovered one in the hover colour, the selected one in the active
    // colour, a hovered or selected spot light with its beam (its shutter, and at its target's distance the outlines of
    // its field and its beam), a directional light with its direction (an arrow from where the light comes from to its
    // anchor). Light mode outlines the background's portals too (their rectangles; a hovered or selected one with a
    // line from its middle to the side it faces, the room's). Camera mode draws none.
    void drawSelectionOverlay(
        ImDrawList& drawList, const SceneSession& session, const SceneSelection& hovered, InteractionMode mode,
        const ScreenProjection& projection
    );
}
