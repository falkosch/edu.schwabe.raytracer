#include "selection_overlay.h"
#include "stdafx.h"

#include "selection_box.h"

#include <imgui.h>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace raytracerui
{
    namespace
    {
        // The selection's colour (a warm orange, apart from the dark style's blue panels), the hovered box's (a light
        // blue) and the faint boxes of Light mode
        constexpr ImU32 ActiveColor = IM_COL32(255, 160, 40, 255);
        constexpr ImU32 HoverColor = IM_COL32(120, 190, 255, 255);
        constexpr ImU32 FaintColor = IM_COL32(255, 255, 255, 70);

        constexpr float HighlightThickness = 2.f;
        constexpr float FaintThickness = 1.f;

        // The faint boxes stop at this many vertices in the draw list: its 16-bit indices reach 65536 vertices, and
        // the OpenGL 2 backend doesn't split larger lists (the Procedural scene's 8000 objects would take 380000); the
        // highlighted boxes after them take a few hundred
        constexpr int FaintVertexBudget = 60000;

        void drawBox(
            ImDrawList& drawList, const primitives::AxisAlignedBoundingBox& box, const ScreenProjection& projection,
            const ImU32 color, const float thickness
        )
        {
            const auto corner = [&box](const unsigned bits)
            {
                return Float4(
                    (bits & 1u) != 0 ? x(box.maximum) : x(box.minimum),
                    (bits & 2u) != 0 ? y(box.maximum) : y(box.minimum),
                    (bits & 4u) != 0 ? z(box.maximum) : z(box.minimum),
                    One<Float>()
                );
            };
            // the twelve edges: from each corner along the axes where it lies at the minimum
            for (auto bits = 0u; bits < 8u; ++bits)
            {
                for (auto axis = 1u; axis < 8u; axis <<= 1u)
                {
                    if ((bits & axis) != 0)
                    {
                        continue;
                    }
                    if (const auto edge = projection.segment(corner(bits), corner(bits | axis)))
                    {
                        drawList.AddLine(ImVec2(x(edge->first), y(edge->first)),
                                         ImVec2(x(edge->second), y(edge->second)), color, thickness);
                    }
                }
            }
        }
    }

    void drawSelectionOverlay(
        ImDrawList& drawList, const SceneSession& session, const SceneSelection& hovered, const InteractionMode mode,
        const ScreenProjection& projection
    )
    {
        // the mode's lights or objects; Camera mode doesn't show them
        if (mode == InteractionMode::Camera)
        {
            return;
        }
        const auto kind = mode == InteractionMode::Light ? SelectionKind::Light : SelectionKind::Object;

        // the faint boxes of the others that may show, the nearest first
        const auto& model = session.model();
        std::vector<std::pair<Float, primitives::AxisAlignedBoundingBox>> faint;
        const auto addFaint = [&](const ASizeT index, const std::optional<primitives::AxisAlignedBoundingBox>& box)
        {
            const auto item = SceneSelection{kind, index};
            if (box && item != session.selection && item != hovered && projection.mayShow(*box))
            {
                faint.emplace_back(projection.depth(primitives::center(*box)), *box);
            }
        };
        if (kind == SelectionKind::Light)
        {
            const auto glowingObjects = session.lightInfos();
            for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
            {
                const auto glowingObject =
                    index < glowingObjects.size() ? glowingObjects[index] : scenemodel::CompiledObjectInfo{};
                addFaint(index, lightBox(model.lights[index], glowingObject, projection));
            }
        }
        else
        {
            const auto objects = session.objectInfos();
            for (auto index = Zero<ASizeT>(); index < std::min(model.objects.size(), objects.size()); ++index)
            {
                addFaint(index, objectBox(objects[index]));
            }
        }
        std::ranges::sort(faint, {}, &std::pair<Float, primitives::AxisAlignedBoundingBox>::first);
        for (const auto& [depth, box] : faint)
        {
            if (drawList.VtxBuffer.Size >= FaintVertexBudget)
            {
                break;
            }
            drawBox(drawList, box, projection, FaintColor, FaintThickness);
        }

        if (hovered.kind == kind && hovered != session.selection)
        {
            if (const auto box = selectionBox(session, hovered, projection))
            {
                drawBox(drawList, *box, projection, HoverColor, HighlightThickness);
            }
        }
        if (session.selection.kind == kind)
        {
            if (const auto box = selectionBox(session, session.selection, projection))
            {
                drawBox(drawList, *box, projection, ActiveColor, HighlightThickness);
            }
        }
    }
}
