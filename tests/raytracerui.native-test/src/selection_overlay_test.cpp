#include "raytracerui_tests.h"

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
                std::make_unique<raytracer::BruteForceSAHKDTreeBalancer>()
            };
        }

        // A point light, a directional light, a ball and a floor (a plane: infinite, no box)
        SceneModel overlayScene()
        {
            SceneModel scene;
            scene.name = "overlay";
            LightModel point;
            point.position = Float3(0.6f, 0.4f, 0.f);
            scene.lights.push_back(point);
            LightModel sun;
            sun.type = LightType::Directional;
            scene.lights.push_back(sun);
            ObjectModel ball;
            ball.placement.scale = Float3(0.3f, 0.3f, 0.3f);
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

        constexpr SceneEntry OverlayScene{"overlay", "Overlay", nullptr, &generateOverlayScene};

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
            camera.setProjection(45.f, Float2(200.f, 200.f), Float2(0.01f, 2.f));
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
                    small.placement.scale = Float3(0.01f, 0.01f, 0.01f);
                    small.placement.translation = Float3(-1.f + 0.04f * static_cast<Float>(column),
                                                         -0.8f + 0.04f * static_cast<Float>(row), 0.f);
                    objects.push_back(small);
                }
            }
            session.commit();
            pending();
            raytracer::Camera camera;
            camera.setProjection(45.f, Float2(200.f, 200.f), Float2(0.01f, 2.f));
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
            camera.setProjection(45.f, Float2(200.f, 200.f), Float2(0.01f, 2.f));
            camera.setViewMatrix(compileCamera(CameraModel{}));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            for (const auto z : {2.f, -5.f, -50.f})
            {
                LightModel light;
                light.position = Float3(0.2f, 0.f, z);
                const auto box = lightBox(light, {}, projection);
                Assert::IsTrue(box.has_value(), L"in front of the camera", LINE_INFO());
                const auto bounds = projection.windowBounds(*box);
                const auto width = x(bounds->second) - x(bounds->first);
                Assert::IsTrue(width >= PointLightBoxPixels && width < 1.2f * PointLightBoxPixels, L"its width",
                               LINE_INFO());
            }
            LightModel behind;
            behind.position = Float3(0.f, 0.f, 5.f);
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
            camera.setProjection(45.f, Float2(200.f, 200.f), Float2(0.01f, 2.f));
            camera.setViewMatrix(compileCamera(session.model().camera));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};
            const SceneSelection sun{SelectionKind::Light, 1};

            const auto withoutAnchor = overlayVertices(session, {}, InteractionMode::Light, projection);
            session.edit().lights[1].anchor = Float3(-0.4f, -0.2f, 0.f);
            const auto anchored = overlayVertices(session, {}, InteractionMode::Light, projection);
            Assert::IsTrue(anchored > withoutAnchor, L"its box, faintly", LINE_INFO());
            Assert::IsTrue(selectionBox(session, sun, projection).has_value(), L"the box at its anchor", LINE_INFO());
            const auto hovered = overlayVertices(session, sun, InteractionMode::Light, projection);
            const auto point = overlayVertices(session, {SelectionKind::Light, 0}, InteractionMode::Light, projection);
            Assert::IsTrue(hovered > point, L"hovered, its box and its direction: more than a point light's box",
                           LINE_INFO());
        }
    };
}
