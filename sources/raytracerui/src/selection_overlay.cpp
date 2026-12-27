#include "selection_overlay.h"
#include "stdafx.h"

#include "selection_box.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace raytracerui
{
    namespace
    {
        // a point on the window as ImGui takes it (its floats, also where Float is double)
        [[nodiscard]] ImVec2 imVec2(const Float2& point)
        {
            return ImVec2(static_cast<float>(x(point)), static_cast<float>(y(point)));
        }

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
        // the OpenGL 2 backend doesn't split larger lists (the Procedural scene's 10000 objects would take 480000); the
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
                        drawList.AddLine(imVec2(edge->first), imVec2(edge->second), color, thickness);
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
                drawList.AddLine(imVec2(edge->first), imVec2(edge->second), color, thickness);
            }
        }

        // An outline across a spot's axis around the center: an ellipse of the half sizes along u and v (x and y of
        // halves; a disc's circle), its points 8 at a time, or a rectangle
        void drawOutline(
            ImDrawList& drawList, const Float4& center, const Float4& u, const Float4& v, const Float4& halves,
            const bool disc, const ScreenProjection& projection, const ImU32 color, const float thickness
        )
        {
            static_assert(DiscSegments % Float8::SIZE == 0);
            Float4 points[DiscSegments];
            auto count = ASizeT{4};
            if (disc)
            {
                count = DiscSegments;
                alignas(YMM_ALIGNMENT) static constexpr Float Indices[Float8::SIZE] = {0, 1, 2, 3, 4, 5, 6, 7};
                const auto step = Float8(Two<Float>() * Pi<Float>() / static_cast<Float>(DiscSegments));
                for (auto first = ASizeT{}; first < DiscSegments; first += Float8::SIZE)
                {
                    Float8 sines, cosines;
                    sincos((Float8(Indices) + Float8(static_cast<Float>(first))) * step, sines, cosines);
                    const auto alongU = cosines * Float8(x(halves));
                    const auto alongV = sines * Float8(y(halves));
                    for (auto lane = ASizeT{}; lane < Float8::SIZE; ++lane)
                    {
                        points[first + lane] =
                            multiplyAdd(u, Float4(alongU[lane]), multiplyAdd(v, Float4(alongV[lane]), center));
                    }
                }
            }
            else
            {
                // the corners counterclockwise from (-u, -v)
                const Float4 signs[4] = {
                    Float4(NegativeOne<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()),
                    Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()),
                    Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()),
                    Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())
                };
                for (auto corner = ASizeT{}; corner < count; ++corner)
                {
                    const auto offsets = halves * signs[corner];
                    points[corner] = multiplyAdd(u, xxxx(offsets), multiplyAdd(v, yyyy(offsets), center));
                }
            }
            for (auto i = ASizeT{}; i < count; ++i)
            {
                drawLine(drawList, points[i], points[(i + 1) % count], projection, color, thickness);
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
            // the half sizes along u and v (a disc's radius along both)
            const auto shutter = select(shutterDisc, xxxx(spot.shutterHalfSize), spot.shutterHalfSize);
            const auto emitter = select(emitterDisc, xxxx(spot.emitterHalfSize), spot.emitterHalfSize);
            // the shutter's outline in its (tilted) plane, the barn doors' opening in front of it
            drawOutline(drawList, origin, spot.shutterTangentU(), spot.shutterTangentV(), shutter, shutterDisc,
                        projection, color, FaintThickness);
            if (spot.hasBarnDoors())
            {
                drawOutline(drawList, multiplyAdd(spot.shutterNormal(), Float4(spot.barnDoorDistance), origin),
                            spot.shutterTangentU(), spot.shutterTangentV(), spot.barnDoorHalfSize, false, projection,
                            color, FaintThickness);
            }
            const auto& u = spot.tangentU;
            const auto& v = spot.tangentV;
            if (!(spot.length > Zero<Float>()))
            {
                return;
            }

            // At the target's distance d (as the untilted shutter has it, a tilted lens with its power along the axis):
            // the field's edge where the emitter's side meets the shutter's other side seen from there, (d / length)
            // (emitter + shutter |scale|), the beam's where they meet on the same side, (d / length) (shutter |scale| -
            // emitter); the scale the shutter's image on the emitter's plane has, (d + length) / d - length * the
            // lens's power (a lens focusing the emitter at d: 0, field and beam the emitter's sharp image)
            const auto end = origin + spot.axis * distance;
            const auto perLength = Float4(distance / spot.length);
            const auto scale = Float4(vectorization::abs(
                (distance + spot.length) / distance
                - spot.length * spot.lensPower * dot3(spot.shutterNormal(), spot.axis)
            ));
            const auto field = multiplyAdd(shutter, scale, emitter) * perLength;
            const auto beam = (shutter * scale - emitter) * perLength;
            drawOutline(drawList, end, u, v, field, shutterDisc, projection, color, FaintThickness);
            if (x(beam) > Zero<Float>() && y(beam) > Zero<Float>())
            {
                drawOutline(drawList, end, u, v, beam, shutterDisc, projection, color & 0x80ffffffu, FaintThickness);
            }
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                const auto shutterSides = shutter * Float4(side);
                const auto fieldSides = field * Float4(side);
                drawLine(drawList, multiplyAdd(u, xxxx(shutterSides), origin), multiplyAdd(u, xxxx(fieldSides), end),
                         projection, color, FaintThickness);
                drawLine(drawList, multiplyAdd(v, yyyy(shutterSides), origin), multiplyAdd(v, yyyy(fieldSides), end),
                         projection, color, FaintThickness);
            }
        }

        // How long a directional light's direction shows from its anchor, and its arrowhead's sides, in pixels
        constexpr auto DirectionPixels = static_cast<Float>(80);
        constexpr float ArrowheadPixels = 8.f;

        // A directional light's direction at its anchor: a line from where the light comes from to the anchor, the
        // arrowhead there
        void drawDirection(
            ImDrawList& drawList, const scenemodel::LightModel& light, const ScreenProjection& projection,
            const ImU32 color
        )
        {
            const auto anchor = convert<Float4>(*light.anchor, One<Float>());
            const auto depth = projection.depth(anchor);
            if (!(depth > Zero<Float>()) || !anyTrue(light.direction != Zero<Float3>()))
            {
                return;
            }
            const auto towardsLight = convert<Float4>(normalize(light.direction), Zero<Float>());
            const auto from = anchor + towardsLight * (DirectionPixels * projection.pixelSize(depth));
            const auto edge = projection.segment(from, anchor);
            if (!edge)
            {
                return;
            }
            const auto start = imVec2(edge->first);
            const auto tip = imVec2(edge->second);
            drawList.AddLine(start, tip, color, HighlightThickness);
            // the arrowhead along the line as the window shows it
            const auto alongX = tip.x - start.x;
            const auto alongY = tip.y - start.y;
            const auto length = std::sqrt(alongX * alongX + alongY * alongY);
            if (!(length > ArrowheadPixels))
            {
                return;
            }
            const auto backX = -alongX / length * ArrowheadPixels;
            const auto backY = -alongY / length * ArrowheadPixels;
            for (const auto side : {Half<float>(), -Half<float>()})
            {
                drawList.AddLine(tip, ImVec2(tip.x + backX - backY * side, tip.y + backY + backX * side), color,
                                 HighlightThickness);
            }
        }

        // The beam of the light: a spot light's cone, a photometric light's aim (to its target), a directional light's
        // direction at its anchor
        void drawLightBeam(
            ImDrawList& drawList, const SceneSession& session, const SceneSelection& item,
            const ScreenProjection& projection, const ImU32 color
        )
        {
            const auto& lights = session.model().lights;
            if (item.kind != SelectionKind::Light || item.index >= lights.size())
            {
                return;
            }
            if (const auto& light = lights[item.index]; light.type == scenemodel::LightType::Spot)
            {
                drawSpotCone(drawList, light, projection, color);
            }
            else if (light.type == scenemodel::LightType::Directional && light.anchor)
            {
                drawDirection(drawList, light, projection, color);
            }
            else if (light.type == scenemodel::LightType::Photometric)
            {
                drawLine(drawList, convert<Float4>(light.position, One<Float>()), convert<Float4>(light.target, One<Float>()),
                         projection, color, FaintThickness);
            }
        }
    }

    namespace
    {
        // A portal's rectangle, and where it is highlighted a line from its middle to the side it faces, a quarter
        // of its smaller side long
        void drawPortal(
            ImDrawList& drawList, const scenemodel::PortalModel& portal, const ScreenProjection& projection,
            const ImU32 color, const float thickness, const bool facing
        )
        {
            const auto corners = portalCorners(portal);
            for (auto corner = Zero<ASizeT>(); corner < corners.size(); ++corner)
            {
                const auto& next = corners[(corner + 1) % corners.size()];
                drawLine(drawList, corners[corner], next, projection, color, thickness);
            }
            if (facing)
            {
                const auto middle = (corners[0] + corners[2]) * Half<Float4>();
                const auto reach = static_cast<Float>(0.25) * std::min(x(portal.size), y(portal.size));
                drawLine(drawList, middle, middle + portalNormal(portal) * Float4(reach), projection, color, thickness);
            }
        }

        // The background's portals: every one faintly, the hovered one and the selection highlighted
        void drawPortals(
            ImDrawList& drawList, const SceneSession& session, const SceneSelection& hovered,
            const ScreenProjection& projection
        )
        {
            const auto& model = session.model();
            if (!showsPortals(model))
            {
                return;
            }
            const auto& portals = model.background.portals;
            for (auto index = Zero<ASizeT>(); index < portals.size(); ++index)
            {
                if (const auto item = SceneSelection{SelectionKind::Portal, index};
                    item != session.selection && item != hovered && drawList.VtxBuffer.Size < FaintVertexBudget)
                {
                    drawPortal(drawList, portals[index], projection, FaintColor, FaintThickness, false);
                }
            }
            if (hovered.kind == SelectionKind::Portal && hovered != session.selection && hovered.index < portals.size())
            {
                drawPortal(drawList, portals[hovered.index], projection, HoverColor, HighlightThickness, true);
            }
            if (const auto& selection = session.selection;
                selection.kind == SelectionKind::Portal && selection.index < portals.size())
            {
                drawPortal(drawList, portals[selection.index], projection, ActiveColor, HighlightThickness, true);
            }
        }
    }

    namespace
    {
        // The handles at the fogs' middles, which the cursor picks them by: every one faintly, the hovered one and the
        // selection highlighted
        void drawFogHandles(
            ImDrawList& drawList, const SceneSession& session, const SceneSelection& hovered,
            const ScreenProjection& projection
        )
        {
            const auto& fogs = session.model().fogs;
            for (auto index = Zero<ASizeT>(); index < fogs.size(); ++index)
            {
                const auto handle = fogHandle(fogs[index], projection);
                if (!handle || !projection.mayShow(*handle))
                {
                    continue;
                }
                const auto item = SceneSelection{SelectionKind::Fog, index};
                const auto highlighted = item == session.selection || item == hovered;
                drawBox(drawList, *handle, projection,
                        item == session.selection ? ActiveColor : highlighted ? HoverColor : FaintColor,
                        highlighted ? HighlightThickness : FaintThickness);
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
        const auto addFaint = [&](const SceneSelection& item,
                                  const std::optional<primitives::AxisAlignedBoundingBox>& box)
        {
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
                addFaint({kind, index}, lightBox(model.lights[index], glowingObject, projection));
            }
        }
        else
        {
            const auto objects = session.objectInfos();
            for (auto index = Zero<ASizeT>(); index < std::min(model.objects.size(), objects.size()); ++index)
            {
                addFaint({kind, index}, objectBox(objects[index]));
            }
            // Object mode takes the fogs too
            const auto volumes = session.fogInfos();
            for (auto index = Zero<ASizeT>(); index < std::min(model.fogs.size(), volumes.size()); ++index)
            {
                addFaint({SelectionKind::Fog, index}, fogBox(model.fogs[index], volumes[index]));
            }
        }
        std::ranges::sort(faint, {}, &std::pair<Float, primitives::AxisAlignedBoundingBox>::first);
        for (const auto& box : faint | std::views::values)
        {
            if (drawList.VtxBuffer.Size >= FaintVertexBudget)
            {
                break;
            }
            drawBox(drawList, box, projection, FaintColor, FaintThickness);
        }

        const auto isShown = [kind](const SceneSelection& item)
        {
            return item.kind == kind || (kind == SelectionKind::Object && item.kind == SelectionKind::Fog);
        };
        if (isShown(hovered) && hovered != session.selection)
        {
            if (const auto box = selectionBox(session, hovered, projection))
            {
                drawBox(drawList, *box, projection, HoverColor, HighlightThickness);
            }
            drawLightBeam(drawList, session, hovered, projection, HoverColor);
        }
        if (isShown(session.selection))
        {
            if (const auto box = selectionBox(session, session.selection, projection))
            {
                drawBox(drawList, *box, projection, ActiveColor, HighlightThickness);
            }
            drawLightBeam(drawList, session, session.selection, projection, ActiveColor);
        }
        if (kind == SelectionKind::Light)
        {
            drawPortals(drawList, session, hovered, projection);
        }
        else
        {
            drawFogHandles(drawList, session, hovered, projection);
        }
    }
}
