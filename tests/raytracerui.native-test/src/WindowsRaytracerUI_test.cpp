#include "raytracerui_tests.h"

#include <WindowsRaytracerUI.h>

#include <cmath>
#include <functional>
#include <limits>
#include <memory>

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

        // A ball (scale 0.5) and a point light above the view
        SceneModel ballScene()
        {
            SceneModel scene;
            scene.name = "ball";
            LightModel key;
            key.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            scene.lights.push_back(key);
            ObjectModel ball;
            ball.name = "ball";
            ball.placement.scale = Half<Float3>();
            scene.objects.push_back(ball);
            return scene;
        }

        SceneModel generateBallScene()
        {
            return ballScene();
        }

        constexpr SceneEntry BallScene{"Tests", "ball", "Ball", nullptr, &generateBallScene};

        // The window without OpenGL and ImGui (hidden): the images it renders don't matter, the test shows it one of
        // its own; it exposes the mode, the picker and the hovered light or object
        class HiddenUI final : public WindowsRaytracerUI
        {
        public:
            using WindowsRaytracerUI::WindowsRaytracerUI;

            // the renders asked for
            int renders{};

            void notifyUpdate(const raytracer::RaytraceConfiguration&) override
            {
            }

            void triggerRaytracing(const bool fastPreview) override
            {
                ++renders;
                WindowsRaytracerUI::triggerRaytracing(fastPreview);
            }

            void showImage(std::shared_ptr<const raytracer::PassIndexMap> map, const ASizeT layout)
            {
                picker.setImage(std::move(map), layout);
            }

            void setMode(const InteractionMode mode)
            {
                interactionMode = mode;
            }

            // The depth map of the image shown, whose rays reach so far, and the explorer's "Focus on a click"
            void showDepths(std::shared_ptr<const raytracer::HDRImage> map, const Float reach)
            {
                renderedDepthMap = std::move(map);
                parameters.maxDistance = reach;
            }

            void awaitFocusClick()
            {
                focusPickPending = true;
            }

            [[nodiscard]] const SceneSelection& hoveredItem() const
            {
                return hovered;
            }

            [[nodiscard]] HWND window() const
            {
                return hWnd;
            }
        };

        // The hidden window over the ball scene from the start camera, with an image whose left half shows the ball and
        // whose right half shows nothing
        struct WindowFixture
        {
            raytracer::Scene scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [this](std::function<void()> work) { pending = std::move(work); }};
            raytracer::Camera camera;
            raytracer::Raytracer raytracer;
            std::unique_ptr<HiddenUI> ui;
            LONG width{};
            LONG height{};
            // the renders asked for before start() and by it
            int rendersConstructed{};
            int rendersStarted{};

            WindowFixture()
            {
                session.open(BallScene, 0, true);
                camera.setViewMatrix(compileCamera(session.model().camera));
                raytracer::RaytraceParameters parameters{};
                parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
                parameters.sceneShader = &scene;
                parameters.cullingOrientation = -1;
                parameters.perspectiveZPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
                parameters.perspectiveFOV = static_cast<Float>(45);
                parameters.samplingFactor = One<Float>();
                parameters.camera = &camera;
                ui = std::make_unique<HiddenUI>(raytracer, parameters, Size2(64, 64), session, true);
                rendersConstructed = ui->renders;
                ui->start();
                rendersStarted = ui->renders;

                RECT client{};
                GetClientRect(ui->window(), &client);
                width = client.right - client.left;
                height = client.bottom - client.top;
                auto map = std::make_shared<raytracer::PassIndexMap>(Size2(2, 1));
                (*map)[0] = objectPassIndex(0);
                ui->showImage(map, session.compiledLayout());
            }

            ~WindowFixture()
            {
                // no image arrives at a window that's gone
                raytracer.stop();
                ui.reset();
            }

            WindowFixture(const WindowFixture&) = delete;
            WindowFixture& operator=(const WindowFixture&) = delete;

            void send(const UINT message, const LONG x, const LONG y) const
            {
                SendMessage(ui->window(), message, 0, MAKELPARAM(x, y));
            }

            // The middle of the window's left (the ball) or right half (nothing)
            LONG leftX() const
            {
                return width / 4;
            }

            LONG rightX() const
            {
                return 3 * width / 4;
            }

            LONG middleY() const
            {
                return height / 2;
            }
        };

        const SceneSelection Ball{SelectionKind::Object, 0};
    }

    TEST_CLASS (WindowsRaytracerUITest)
    {
        public
        :
        // The first render starts once the window is constructed whole, by start(): one that the base class's
        // constructor started went to the base class's handlers, not the derived window's, and its image to nobody
        TEST_METHOD(theFirstRenderStartsWithStartNotWithTheConstructor)
        {
            enterDataDirectory();
            const WindowFixture fixture;
            Assert::AreEqual(0, fixture.rendersConstructed, L"none while it is constructed", LINE_INFO());
            Assert::AreEqual(1, fixture.rendersStarted, L"the derived window's, once", LINE_INFO());
        }

        // The cursor hovers what the mode picks; a left click selects it, or nothing
        TEST_METHOD(hoversAndClicksSelect)
        {
            enterDataDirectory();
            WindowFixture fixture;
            Assert::IsTrue(fixture.width > 8 && fixture.height > 8, L"a window", LINE_INFO());
            fixture.ui->setMode(InteractionMode::Object);

            fixture.send(WM_MOUSEMOVE, fixture.leftX(), fixture.middleY());
            Assert::IsTrue(fixture.ui->hoveredItem() == Ball, L"hovers the ball", LINE_INFO());
            Assert::IsTrue(fixture.session.selection == SceneSelection{}, L"hovering selects nothing", LINE_INFO());

            fixture.send(WM_LBUTTONDOWN, fixture.leftX(), fixture.middleY());
            fixture.send(WM_MOUSEMOVE, fixture.leftX() + 2, fixture.middleY() + 1);
            fixture.send(WM_LBUTTONUP, fixture.leftX() + 2, fixture.middleY() + 1);
            Assert::IsTrue(fixture.session.selection == Ball, L"a click selects the ball", LINE_INFO());
            Assert::AreEqual(
                Half<Float>(), fixture.session.model().objects[0].placement.scale[0], L"not scaled", LINE_INFO()
            );

            fixture.send(WM_MOUSEMOVE, fixture.rightX(), fixture.middleY());
            Assert::IsTrue(fixture.ui->hoveredItem() == SceneSelection{}, L"hovers nothing", LINE_INFO());
            fixture.send(WM_LBUTTONDOWN, fixture.rightX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.rightX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == SceneSelection{}, L"a click on nothing selects nothing",
                           LINE_INFO());

            fixture.ui->setMode(InteractionMode::Light);
            fixture.send(WM_LBUTTONDOWN, fixture.leftX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.leftX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == SceneSelection{}, L"Light mode doesn't pick the ball",
                           LINE_INFO());

            fixture.send(WM_MOUSELEAVE, 0, 0);
            Assert::IsTrue(fixture.ui->hoveredItem() == SceneSelection{}, L"left the window", LINE_INFO());
        }

        // E cycles through the display modes and shows the last render's outputs without rendering again
        TEST_METHOD(eCyclesTheDisplayModesWithoutRendering)
        {
            enterDataDirectory();
            WindowFixture fixture;
            const auto renders = fixture.ui->renders;
            for (const auto mode : {DisplayMode::TimingMap, DisplayMode::DepthMap, DisplayMode::SpectralImage,
                                    DisplayMode::Image})
            {
                SendMessage(fixture.ui->window(), WM_KEYUP, 'E', 0);
                Assert::IsTrue(fixture.ui->getDisplayMode() == mode, L"the next mode", LINE_INFO());
            }
            Assert::AreEqual(renders, fixture.ui->renders, L"no render", LINE_INFO());
        }

        // Keys that move the camera while they are held are up again once the window has lost the keyboard: another
        // window gets the message that they are released
        TEST_METHOD(keysAreUpOnceTheWindowLosesTheKeyboard)
        {
            enterDataDirectory();
            WindowFixture fixture;
            constexpr WPARAM MovementTimer = 1;
            // whether the view moves with the timer that moves it while a key is held
            const auto moves = [&fixture]
            {
                const auto origin = [&fixture] { return fixture.camera.getViewMatrix() * OneW<Float4>(); };
                const auto before = origin();
                SendMessage(fixture.ui->window(), WM_TIMER, MovementTimer, 0);
                return !allTrue(before == origin());
            };
            Assert::IsFalse(moves(), L"no key", LINE_INFO());
            SendMessage(fixture.ui->window(), WM_KEYDOWN, 'W', 0);
            Assert::IsTrue(moves(), L"held", LINE_INFO());
            SendMessage(fixture.ui->window(), WM_KEYUP, 'W', 0);
            Assert::IsFalse(moves(), L"released", LINE_INFO());
            SendMessage(fixture.ui->window(), WM_KEYDOWN, 'W', 0);
            SendMessage(fixture.ui->window(), WM_KEYDOWN, 'A', 0);
            SendMessage(fixture.ui->window(), WM_KILLFOCUS, 0, 0);
            Assert::IsFalse(moves(), L"another window has the keyboard", LINE_INFO());
        }

        // Camera mode leaves the lights and objects alone: it hovers nothing, and a click keeps the selection
        TEST_METHOD(cameraModeNeitherHoversNorSelects)
        {
            enterDataDirectory();
            WindowFixture fixture;
            fixture.ui->setMode(InteractionMode::Object);
            fixture.send(WM_MOUSEMOVE, fixture.leftX(), fixture.middleY());
            Assert::IsTrue(fixture.ui->hoveredItem() == Ball, L"Object mode hovers the ball", LINE_INFO());

            SendMessage(fixture.ui->window(), WM_KEYUP, '1', 0);
            Assert::IsTrue(fixture.ui->hoveredItem() == SceneSelection{}, L"switched to Camera mode", LINE_INFO());
            fixture.send(WM_MOUSEMOVE, fixture.leftX() + 1, fixture.middleY());
            Assert::IsTrue(fixture.ui->hoveredItem() == SceneSelection{}, L"hovers nothing", LINE_INFO());

            fixture.session.selection = {SelectionKind::Light, 0};
            fixture.send(WM_LBUTTONDOWN, fixture.leftX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.leftX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == SceneSelection{SelectionKind::Light, 0},
                           L"a click over the ball keeps the selection", LINE_INFO());
            fixture.send(WM_LBUTTONDOWN, fixture.rightX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.rightX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == SceneSelection{SelectionKind::Light, 0},
                           L"so does a click on nothing", LINE_INFO());
        }

        // A left drag further than the click's tolerance scales the selection in Object mode and keeps it selected
        TEST_METHOD(dragsScaleInsteadOfClicking)
        {
            enterDataDirectory();
            WindowFixture fixture;
            fixture.ui->setMode(InteractionMode::Object);
            fixture.session.selection = Ball;

            fixture.send(WM_LBUTTONDOWN, fixture.rightX() - 10, fixture.middleY());
            fixture.send(WM_MOUSEMOVE, fixture.rightX(), fixture.middleY());
            Assert::IsTrue(fixture.ui->hoveredItem() == SceneSelection{}, L"nothing hovered while dragging",
                           LINE_INFO());
            fixture.send(WM_LBUTTONUP, fixture.rightX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == Ball, L"still the ball", LINE_INFO());
            // 10 pixels to the right: 1 + 10 * 0.02
            Assert::AreEqual(
                static_cast<Float>(0.6), fixture.session.model().objects[0].placement.scale[0],
                static_cast<Float>(1e-5), L"scaled from the press", LINE_INFO()
            );
            Assert::IsTrue(static_cast<bool>(fixture.pending), L"committed", LINE_INFO());
        }

        // After the explorer's "Focus on a click", the next left click sets the lens's focus distance to what the image
        // shows there, by the render's depth map, and selects nothing; a click at the background leaves it
        TEST_METHOD(aClickFocusesTheLensOnWhatItShows)
        {
            enterDataDirectory();
            WindowFixture fixture;
            fixture.ui->setMode(InteractionMode::Object);
            fixture.session.edit().camera.lens = LensModel{};
            // the left half's ray goes 2 on from the near plane (0.01 from the camera), the right half's hits nothing
            constexpr auto Reach = std::numeric_limits<Float>::max();
            auto depths = std::make_shared<raytracer::HDRImage>(Size2(2, 1));
            depths->getData()[0] = Float4(static_cast<Float>(std::log(2.0)));
            depths->getData()[1] = Float4(std::log(Reach));
            fixture.ui->showDepths(depths, Reach);
            const auto renders = fixture.ui->renders;

            // (just left of the middle: along the view's axis)
            fixture.ui->awaitFocusClick();
            fixture.send(WM_LBUTTONDOWN, fixture.width / 2 - 1, fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.width / 2 - 1, fixture.middleY());
            const auto& lens = fixture.session.model().camera.lens;
            Assert::IsTrue(lens && lens->focusDistance, L"a focus distance", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(2.01), *lens->focusDistance, static_cast<Float>(1e-3), L"the depth there",
                LINE_INFO()
            );
            Assert::IsTrue(fixture.session.selection == SceneSelection{}, L"the click selected nothing", LINE_INFO());
            Assert::AreEqual(renders + 1, fixture.ui->renders, L"rendered through the lens", LINE_INFO());

            fixture.ui->awaitFocusClick();
            fixture.send(WM_LBUTTONDOWN, fixture.rightX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.rightX(), fixture.middleY());
            Assert::AreEqual(
                static_cast<Float>(2.01), *lens->focusDistance, static_cast<Float>(1e-3), L"the background: as it was",
                LINE_INFO()
            );

            // the click after it picks again
            fixture.send(WM_LBUTTONDOWN, fixture.leftX(), fixture.middleY());
            fixture.send(WM_LBUTTONUP, fixture.leftX(), fixture.middleY());
            Assert::IsTrue(fixture.session.selection == Ball, L"selects the ball", LINE_INFO());
        }

        // Light mode's right-drag moves a directional light's anchor along z (its direction stays); without an anchor
        // the light stays
        TEST_METHOD(rightDragMovesADirectionalLightsAnchor)
        {
            enterDataDirectory();
            WindowFixture fixture;
            fixture.ui->setMode(InteractionMode::Light);
            auto& sun = fixture.session.edit().lights[0];
            sun.type = LightType::Directional;
            sun.direction = Float3(Zero<Float>(), One<Float>(), One<Float>());
            sun.anchor = Float3(Half<Float>(), Half<Float>(), Zero<Float>());
            fixture.session.selection = {SelectionKind::Light, 0};

            const auto drag = [&fixture]
            {
                fixture.send(WM_RBUTTONDOWN, fixture.rightX() - 10, fixture.middleY());
                fixture.send(WM_MOUSEMOVE, fixture.rightX(), fixture.middleY());
                fixture.send(WM_RBUTTONUP, fixture.rightX(), fixture.middleY());
            };
            drag();
            const auto& light = fixture.session.model().lights[0];
            // 10 pixels to the right: 10 * 0.02
            Assert::AreEqual(
                static_cast<Float>(0.2), (*light.anchor)[2], static_cast<Float>(1e-5), L"the anchor moved", LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), light.direction[2], L"the direction stays", LINE_INFO());

            fixture.session.edit().lights[0].anchor.reset();
            drag();
            Assert::IsFalse(fixture.session.model().lights[0].anchor.has_value(), L"no anchor, nothing moves",
                            LINE_INFO());
        }

        // With a fog selected, Object mode's right-drag moves it along z and the left-drag scales it (a box's size, a
        // form's scale); one that is everywhere stays, and the objects with it
        TEST_METHOD(dragsMoveAndScaleTheSelectedFog)
        {
            enterDataDirectory();
            WindowFixture fixture;
            fixture.ui->setMode(InteractionMode::Object);
            auto& fogs = fixture.session.edit().fogs;
            fogs.emplace_back();
            fogs[0].shape = raytracer::FogShape::Box;
            fogs[0].size = One<Float3>();
            fixture.session.selection = {SelectionKind::Fog, 0};

            const auto drag = [&fixture](const UINT down, const UINT up)
            {
                fixture.send(down, fixture.rightX() - 10, fixture.middleY());
                fixture.send(WM_MOUSEMOVE, fixture.rightX(), fixture.middleY());
                fixture.send(up, fixture.rightX(), fixture.middleY());
            };
            const auto tolerance = static_cast<Float>(1e-5);
            const auto& fog = fixture.session.model().fogs[0];
            drag(WM_RBUTTONDOWN, WM_RBUTTONUP);
            Assert::AreEqual(static_cast<Float>(0.2), fog.position[2], tolerance, L"moved", LINE_INFO());
            drag(WM_LBUTTONDOWN, WM_LBUTTONUP);
            Assert::AreEqual(static_cast<Float>(1.2), fog.size[0], tolerance, L"scaled", LINE_INFO());
            Assert::AreEqual(One<Float>(), fog.scale[0], tolerance, L"not the form's scale", LINE_INFO());
            fixture.session.edit().fogs[0].shape = raytracer::FogShape::Form;
            drag(WM_LBUTTONDOWN, WM_LBUTTONUP);
            Assert::AreEqual(static_cast<Float>(1.2), fog.scale[0], tolerance, L"a form's scale", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.2), fog.size[0], tolerance, L"not the size", LINE_INFO());

            fixture.session.edit().fogs[0].shape = raytracer::FogShape::Everywhere;
            const auto before = fixture.session.model();
            drag(WM_RBUTTONDOWN, WM_RBUTTONUP);
            drag(WM_LBUTTONDOWN, WM_LBUTTONUP);
            Assert::IsTrue(before.fogs[0] == fixture.session.model().fogs[0], L"everywhere: it stays", LINE_INFO());
            Assert::AreEqual(before.objects[0].placement.scale[0],
                             fixture.session.model().objects[0].placement.scale[0], L"the ball stays", LINE_INFO());
        }
    };
}
