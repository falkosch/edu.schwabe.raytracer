#include "selection_overlay.h"
#include "stdafx.h"

#include "selection_box.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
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

        // a disc's outline as a polygon of this many edges
        constexpr ASizeT DiscSegments = 48;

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

    namespace
    {
        void drawLine(
            ImDrawList& drawList, const Float4& from, const Float4& to, const ScreenProjection& projection,
            const ImU32 color, const float thickness
        )
        {
            if (const auto edge = projection.segment(from, to))
            {
                drawList.AddLine(ImVec2(x(edge->first), y(edge->first)), ImVec2(x(edge->second), y(edge->second)), color,
                                 thickness);
            }
        }

        // An outline across a spot's axis around the center: an ellipse of the half sizes along u and v (a disc's
        // circle), or a rectangle
        void drawOutline(
            ImDrawList& drawList, const Float4& center, const Float4& u, const Float4& v, const Float halfU,
            const Float halfV, const bool disc, const ScreenProjection& projection, const ImU32 color,
            const float thickness
        )
        {
            const auto count = disc ? DiscSegments : ASizeT{4};
            const auto point = [&](const ASizeT i)
            {
                if (disc)
                {
                    const auto angle = Two<Float>() * Pi<Float>() * static_cast<Float>(i) / static_cast<Float>(count);
                    return center + u * (halfU * std::cos(angle)) + v * (halfV * std::sin(angle));
                }
                const auto signU = i == 1 || i == 2 ? One<Float>() : NegativeOne<Float>();
                const auto signV = i >= 2 ? One<Float>() : NegativeOne<Float>();
                return center + u * (halfU * signU) + v * (halfV * signV);
            };
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                drawLine(drawList, point(i), point((i + One<ASizeT>()) % count), projection, color, thickness);
            }
        }

        // A spot light's beam: its shutter, and at the target's distance the outlines of its field (where its light
        // ends) and of its beam (where its full light ends), the field joined to the shutter along the spot's sides
        void drawSpotCone(
            ImDrawList& drawList, const scenemodel::LightModel& light, const ScreenProjection& projection,
            const ImU32 color
        )
        {
            const auto spot = scenemodel::compileSpot(light);
            const auto origin = convert<Float4>(light.position, One<Float>());
            const auto targetDistance = length3(convert<Float4>(light.target - light.position, Zero<Float>()));
            const auto distance = targetDistance > Zero<Float>() ? targetDistance : One<Float>();
            const auto shutterDisc = spot.shutterShape == raytracer::SpotShape::Disc;
            const auto emitterDisc = spot.emitterShape == raytracer::SpotShape::Disc;
            const auto shutterU = x(spot.shutterHalfSize);
            const auto shutterV = shutterDisc ? shutterU : y(spot.shutterHalfSize);
            const auto emitterU = x(spot.emitterHalfSize);
            const auto emitterV = emitterDisc ? emitterU : y(spot.emitterHalfSize);
            const auto& u = spot.tangentU;
            const auto& v = spot.tangentV;
            drawOutline(drawList, origin, u, v, shutterU, shutterV, shutterDisc, projection, color, FaintThickness);
            if (!(spot.length > Zero<Float>()))
            {
                return;
            }

            // the field's edge runs from the emitter's one side through the shutter's other, the beam's through the
            // same side
            const auto end = origin + spot.axis * distance;
            const auto perLength = distance / spot.length;
            const auto fieldU = shutterU + (shutterU + emitterU) * perLength;
            const auto fieldV = shutterV + (shutterV + emitterV) * perLength;
            const auto beamU = shutterU + (shutterU - emitterU) * perLength;
            const auto beamV = shutterV + (shutterV - emitterV) * perLength;
            drawOutline(drawList, end, u, v, fieldU, fieldV, shutterDisc, projection, color, FaintThickness);
            if (beamU > Zero<Float>() && beamV > Zero<Float>())
            {
                drawOutline(drawList, end, u, v, beamU, beamV, shutterDisc, projection, color & 0x80ffffffu,
                            FaintThickness);
            }
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                drawLine(drawList, origin + u * (shutterU * side), end + u * (fieldU * side), projection, color,
                         FaintThickness);
                drawLine(drawList, origin + v * (shutterV * side), end + v * (fieldV * side), projection, color,
                         FaintThickness);
            }
        }

        // The cone of the light, if it's a spot light
        void drawLightCone(
            ImDrawList& drawList, const SceneSession& session, const SceneSelection& item,
            const ScreenProjection& projection, const ImU32 color
        )
        {
            const auto& lights = session.model().lights;
            if (item.kind == SelectionKind::Light && item.index < lights.size()
                && lights[item.index].type == scenemodel::LightType::Spot)
            {
                drawSpotCone(drawList, lights[item.index], projection, color);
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
            drawLightCone(drawList, session, hovered, projection, HoverColor);
        }
        if (session.selection.kind == kind)
        {
            if (const auto box = selectionBox(session, session.selection, projection))
            {
                drawBox(drawList, *box, projection, ActiveColor, HighlightThickness);
            }
            drawLightCone(drawList, session, session.selection, projection, ActiveColor);
        }
    }
}
