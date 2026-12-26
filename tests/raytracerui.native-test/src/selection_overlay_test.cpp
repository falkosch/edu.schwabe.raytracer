#include "raytracerui_tests.h"

#include <raytracing/common/float_array.h>

#include <ScreenProjection.h>
#include <selection_box.h>
#include <selection_overlay.h>

#include <imgui.h>

#include <functional>

namespace raytracerui::test
{
    namespace
    {
        raytracer::Scene makeScene()
        {
            return raytracer::Scene{
                std::make_unique<raytracer::WideKDTreeTraverser<raytracer::SceneIntersection>>(),
                std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
            };
        }

        // A point light, a directional light, a ball and a floor (a plane: infinite, no box)
        SceneModel overlayScene()
        {
            SceneModel scene;
            scene.name = "overlay";
            LightModel point;
            point.position = Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>());
            scene.lights.push_back(point);
            LightModel sun;
            sun.type = LightType::Directional;
            scene.lights.push_back(sun);
            ObjectModel ball;
            ball.placement.scale = Float3(static_cast<Float>(0.3));
            scene.objects.push_back(ball);
            ObjectModel floor;
            floor.form.kind = FormKind::Plane;
            scene.objects.push_back(floor);
            return scene;
        }

        SceneModel generateOverlayScene()
        {
            return overlayScene();
        }

        constexpr SceneEntry OverlayScene{"Tests", "overlay", "Overlay", nullptr, &generateOverlayScene};

        // The vertices the overlay adds to the background draw list of one frame (a context without a window)
        int overlayVertices(const SceneSession& session, const SceneSelection& hovered, const InteractionMode mode,
                            const ScreenProjection& projection)
        {
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.DisplaySize = ImVec2(200.f, 200.f);
            io.IniFilename = nullptr;
            unsigned char* pixels{};
            auto width = 0;
            auto height = 0;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
            ImGui::NewFrame();
            auto& drawList = *ImGui::GetBackgroundDrawList();
            const auto before = drawList.VtxBuffer.Size;
            drawSelectionOverlay(drawList, session, hovered, mode, projection);
            const auto added = drawList.VtxBuffer.Size - before;
            ImGui::Render();
            ImGui::DestroyContext();
            return added;
        }
    }

    TEST_CLASS (SelectionOverlayTest)
    {
        public
        :
        // Object mode outlines every object, Light mode every light, faintly; the hovered one in the hover colour, the
        // selected one in the active colour, each once. Camera mode outlines nothing.
        TEST_METHOD(outlinesTheModesObjectsOrLights)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection nothing{};
            const SceneSelection ball{SelectionKind::Object, 0};
            const SceneSelection floor{SelectionKind::Object, 1};
            const SceneSelection point{SelectionKind::Light, 0};
            const SceneSelection sun{SelectionKind::Light, 1};

            const auto faintBall = overlayVertices(session, nothing, InteractionMode::Object, projection);
            Assert::IsTrue(faintBall > 0, L"Object mode: the ball's box (the floor has none)", LINE_INFO());
            const auto hoveredBall = overlayVertices(session, ball, InteractionMode::Object, projection);
            Assert::IsTrue(hoveredBall > 0, L"the hovered ball", LINE_INFO());
            Assert::AreEqual(faintBall, overlayVertices(session, point, InteractionMode::Object, projection),
                             L"Object mode hovers no lights", LINE_INFO());
            session.selection = ball;
            Assert::AreEqual(hoveredBall, overlayVertices(session, nothing, InteractionMode::Object, projection),
                             L"the selected ball, as thick", LINE_INFO());
            Assert::AreEqual(hoveredBall, overlayVertices(session, ball, InteractionMode::Object, projection),
                             L"hovered and selected: once", LINE_INFO());

            const auto faintPoint = overlayVertices(session, nothing, InteractionMode::Light, projection);
            Assert::IsTrue(faintPoint > 0, L"Light mode: the point light's box, not the selected ball's", LINE_INFO());
            Assert::AreEqual(hoveredBall, overlayVertices(session, point, InteractionMode::Light, projection),
                             L"the hovered point light instead", LINE_INFO());
            Assert::AreEqual(faintPoint, overlayVertices(session, sun, InteractionMode::Light, projection),
                             L"the sun has no box", LINE_INFO());

            for (const auto& hovered : {nothing, ball, point})
            {
                Assert::AreEqual(0, overlayVertices(session, hovered, InteractionMode::Camera, projection),
                                 L"Camera mode: nothing", LINE_INFO());
            }

            session.selection = floor;
            Assert::AreEqual(faintBall, overlayVertices(session, nothing, InteractionMode::Object, projection),
                             L"the selected floor has no box", LINE_INFO());
            Assert::IsFalse(selectionBox(session, floor, projection).has_value(), L"the floor's box", LINE_INFO());
            Assert::IsFalse(selectionBox(session, sun, projection).has_value(), L"the sun's box", LINE_INFO());
            Assert::IsFalse(selectionBox(session, {SelectionKind::Object, 2}, projection).has_value(),
                            L"no such object", LINE_INFO());
        }

        // Light mode outlines a background's portals: faintly, and the hovered or selected one with the line to the
        // side it faces. Not the portals of a colour, nor in the other modes.
        TEST_METHOD(lightModeOutlinesThePortals)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection nothing{};
            const SceneSelection portal{SelectionKind::Portal, 0};

            const auto lights = overlayVertices(session, nothing, InteractionMode::Light, projection);
            const auto objects = overlayVertices(session, nothing, InteractionMode::Object, projection);
            session.edit().background.portals.emplace_back();
            Assert::AreEqual(lights, overlayVertices(session, nothing, InteractionMode::Light, projection),
                             L"a colour's portals don't show", LINE_INFO());
            session.edit().background.kind = BackgroundKind::Sky;
            const auto faint = overlayVertices(session, nothing, InteractionMode::Light, projection);
            Assert::IsTrue(faint > lights, L"the portal's rectangle", LINE_INFO());
            const auto hovered = overlayVertices(session, portal, InteractionMode::Light, projection);
            Assert::IsTrue(hovered > faint, L"hovered: with the line to its side", LINE_INFO());
            session.selection = portal;
            Assert::AreEqual(hovered, overlayVertices(session, nothing, InteractionMode::Light, projection),
                             L"selected: the same", LINE_INFO());
            Assert::AreEqual(hovered, overlayVertices(session, portal, InteractionMode::Light, projection),
                             L"hovered and selected: once", LINE_INFO());
            Assert::AreEqual(objects, overlayVertices(session, nothing, InteractionMode::Object, projection),
                             L"Object mode shows none", LINE_INFO());
            Assert::AreEqual(0, overlayVertices(session, portal, InteractionMode::Camera, projection),
                             L"Camera mode shows none", LINE_INFO());

            // the corners around the middle, the rectangle facing +z unturned
            PortalModel turned;
            turned.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            turned.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            turned.size = Float2(static_cast<Float>(4), Two<Float>());
            const auto corners = portalCorners(turned);
            const auto facing = portalNormal(turned);
            Assert::AreEqual(One<Float>(), x(facing), static_cast<Float>(1e-5), L"turned about y: facing +x",
                             LINE_INFO());
            for (const auto& corner : corners)
            {
                Assert::AreEqual(One<Float>(), x(corner), static_cast<Float>(1e-5), L"in its plane", LINE_INFO());
                Assert::AreEqual(One<Float>(), std::abs(y(corner) - Two<Float>()), static_cast<Float>(1e-5),
                                 L"half its height from the middle", LINE_INFO());
                Assert::AreEqual(Two<Float>(), std::abs(z(corner) - static_cast<Float>(3)), static_cast<Float>(1e-5),
                                 L"half its width from the middle", LINE_INFO());
            }
            // counterclockwise seen from the side it faces
            Assert::IsTrue(dot3(cross3(corners[1] - corners[0], corners[3] - corners[0]), facing) > Zero<Float>(),
                           L"the corners' order", LINE_INFO());
        }

        // Object mode outlines the fogs: the box and the handle at the middle, faintly or highlighted; none for a fog that
        // is everywhere, nor in the other modes
        TEST_METHOD(objectModeOutlinesTheFogs)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection nothing{};
            const SceneSelection fog{SelectionKind::Fog, 0};

            const auto lights = overlayVertices(session, nothing, InteractionMode::Light, projection);
            const auto objects = overlayVertices(session, nothing, InteractionMode::Object, projection);
            session.edit().fogs.emplace_back();
            session.commit();
            pending();
            Assert::AreEqual(objects, overlayVertices(session, fog, InteractionMode::Object, projection),
                             L"everywhere: no box", LINE_INFO());
            Assert::IsFalse(selectionBox(session, fog, projection).has_value(), L"no bounds", LINE_INFO());

            session.edit().fogs[0].shape = raytracer::FogShape::Ellipsoid;
            session.edit().fogs[0].size = Half<Float3>();
            session.commit();
            pending();
            const auto faint = overlayVertices(session, nothing, InteractionMode::Object, projection);
            Assert::IsTrue(faint > objects, L"its box and its handle", LINE_INFO());
            const auto hovered = overlayVertices(session, fog, InteractionMode::Object, projection);
            Assert::IsTrue(hovered > objects, L"hovered", LINE_INFO());
            session.selection = fog;
            Assert::AreEqual(hovered, overlayVertices(session, nothing, InteractionMode::Object, projection),
                             L"selected: the same", LINE_INFO());
            Assert::AreEqual(hovered, overlayVertices(session, fog, InteractionMode::Object, projection),
                             L"hovered and selected: once", LINE_INFO());
            Assert::AreEqual(lights, overlayVertices(session, fog, InteractionMode::Light, projection),
                             L"Light mode shows none", LINE_INFO());
            Assert::AreEqual(0, overlayVertices(session, fog, InteractionMode::Camera, projection),
                             L"Camera mode shows none", LINE_INFO());
            const auto box = selectionBox(session, fog, projection);
            Assert::IsTrue(box.has_value(), L"its bounds", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), x(box->maximum), static_cast<Float>(1e-6), L"half its size",
                             LINE_INFO());
        }

        // Many objects: the faint boxes stop before the draw list's 16-bit indices run out, the selection still shows
        TEST_METHOD(faintBoxesStayWithinTheDrawListsVertices)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            // 2000 small balls in front of the camera
            auto& objects = session.edit().objects;
            for (auto row = 0; row < 40; ++row)
            {
                for (auto column = 0; column < 50; ++column)
                {
                    ObjectModel small;
                    small.placement.scale = Float3(static_cast<Float>(0.01));
                    small.placement.translation = Float3(
                        NegativeOne<Float>() + static_cast<Float>(0.04) * static_cast<Float>(column),
                        static_cast<Float>(-0.8) + static_cast<Float>(0.04) * static_cast<Float>(row), Zero<Float>()
                    );
                    objects.push_back(small);
                }
            }
            session.commit();
            pending();
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};

            const auto all = overlayVertices(session, {}, InteractionMode::Object, projection);
            Assert::IsTrue(all > 50000 && all < 65536, L"as many as the draw list takes", LINE_INFO());
            session.selection = {SelectionKind::Object, 0};
            const auto selected = overlayVertices(session, {}, InteractionMode::Object, projection);
            Assert::IsTrue(selected > all && selected < 65536, L"and the selection's box", LINE_INFO());
        }

        // A point light's box shows PointLightBoxPixels wide wherever the light is
        TEST_METHOD(pointLightBoxesShowAsWideAtAnyDistance)
        {
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(CameraModel{}));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            for (const auto z : raytracer::floatArray({2, -5, -50}))
            {
                LightModel light;
                light.position = Float3(static_cast<Float>(0.2), Zero<Float>(), z);
                const auto box = lightBox(light, {}, projection);
                Assert::IsTrue(box.has_value(), L"in front of the camera", LINE_INFO());
                const auto bounds = projection.windowBounds(*box);
                const auto width = x(bounds->second) - x(bounds->first);
                Assert::IsTrue(
                    width >= PointLightBoxPixels && width < static_cast<Float>(1.2) * PointLightBoxPixels, L"its width",
                    LINE_INFO()
                );
            }
            LightModel behind;
            behind.position = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(5));
            Assert::IsFalse(lightBox(behind, {}, projection).has_value(), L"behind the camera", LINE_INFO());
        }

        // A directional light with an anchor shows its box there, faintly in Light mode, hovered with its direction
        TEST_METHOD(anchoredDirectionalLightsShowTheirBoxAndDirection)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection sun{SelectionKind::Light, 1};

            const auto withoutAnchor = overlayVertices(session, {}, InteractionMode::Light, projection);
            session.edit().lights[1].anchor = Float3(static_cast<Float>(-0.4), static_cast<Float>(-0.2), Zero<Float>());
            const auto anchored = overlayVertices(session, {}, InteractionMode::Light, projection);
            Assert::IsTrue(anchored > withoutAnchor, L"its box, faintly", LINE_INFO());
            Assert::IsTrue(selectionBox(session, sun, projection).has_value(), L"the box at its anchor", LINE_INFO());
            const auto hovered = overlayVertices(session, sun, InteractionMode::Light, projection);
            const auto point = overlayVertices(session, {SelectionKind::Light, 0}, InteractionMode::Light, projection);
            Assert::IsTrue(hovered > point, L"hovered, its box and its direction: more than a point light's box",
                           LINE_INFO());
        }

        // A hovered spotlight shows its beam: the shutter and, at its target, the field's and the beam's outlines.
        // Discs are polygons of many edges, rectangles have four.
        TEST_METHOD(hoveredSpotlightsShowTheirBeam)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [&](std::function<void()> work) { pending = std::move(work); }};
            session.open(OverlayScene, 0, true);
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection spot{SelectionKind::Light, 0};

            const auto point = overlayVertices(session, spot, InteractionMode::Light, projection);
            auto& light = session.edit().lights[0];
            light.type = LightType::Spot;
            light.target = Float3(static_cast<Float>(0.3), Zero<Float>(), Zero<Float>());
            light.spot.emitter.shape = SpotOutlineShape::Rectangle;
            light.spot.shutter.shape = SpotOutlineShape::Rectangle;
            const auto rectangles = overlayVertices(session, spot, InteractionMode::Light, projection);
            Assert::IsTrue(rectangles > point, L"a beam of rectangles: more than the light's box", LINE_INFO());
            light.spot.emitter.shape = SpotOutlineShape::Disc;
            light.spot.shutter.shape = SpotOutlineShape::Disc;
            const auto discs = overlayVertices(session, spot, InteractionMode::Light, projection);
            Assert::IsTrue(discs > rectangles, L"a beam of discs: more edges", LINE_INFO());
            Assert::AreEqual(
                overlayVertices(session, {}, InteractionMode::Object, projection),
                overlayVertices(session, spot, InteractionMode::Object, projection), L"no beam in Object mode",
                LINE_INFO()
            );
        }
    };
}
