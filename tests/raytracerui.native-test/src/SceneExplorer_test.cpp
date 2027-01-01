#include "raytracerui_tests.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace raytracerui::test
{
    namespace
    {
        std::wstring wide(const std::string_view text)
        {
            return {text.begin(), text.end()};
        }

        raytracer::Scene makeScene()
        {
            return raytracer::Scene{
                std::make_unique<raytracer::WideKDTreeTraverser<raytracer::SceneIntersection>>(),
                std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
            };
        }

        // An ImGui context without a window or renderer: frames of a fixed display size, the fonts built
        class ImGuiFrames
        {
        public:
            ImGuiFrames()
            {
                ImGui::CreateContext();
                auto& io = ImGui::GetIO();
                io.DisplaySize = ImVec2(1280.f, 1000.f);
                io.IniFilename = nullptr;
                io.LogFilename = nullptr;
                unsigned char* pixels{};
                auto width = 0;
                auto height = 0;
                io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
            }

            ~ImGuiFrames()
            {
                ImGui::DestroyContext();
            }

            ImGuiFrames(const ImGuiFrames&) = delete;
            ImGuiFrames& operator=(const ImGuiFrames&) = delete;

            // Draws the panel in one frame, twice where tree nodes open and lists lay out on the first one
            SceneExplorer::Changes draw(SceneExplorer& explorer, SceneSession& session, const ASizeT times = 2)
            {
                SceneExplorer::Changes changes;
                for (auto frame = Zero<ASizeT>(); frame < times; ++frame)
                {
                    ImGui::GetIO().DeltaTime = 1.f / 60.f;
                    ImGui::NewFrame();
                    auto open = true;
                    const auto drawn = explorer.draw(session, open, view);
                    changes.scene |= drawn.scene;
                    changes.camera |= drawn.camera;
                    ImGui::Render();
                }
                return changes;
            }

        private:
            SceneExplorer::View view{compileCamera(CameraModel{}), static_cast<Float>(45)};
        };

        // Dear ImGui Test Engine on the context of ImGuiFrames: a test drives the panel as a user does (it moves the
        // mouse to a widget, clicks, drags and types), the panel drawn each frame until the test is done. Tests run on
        // the engine's coroutine, between the frames: they check with IM_CHECK (which ends the test), not Assert.
        class PanelDriver
        {
        public:
            using Test = std::function<void(ImGuiTestContext*)>;

            // What the panel reported changed while the tests ran
            SceneExplorer::Changes changes{};

            PanelDriver(SceneExplorer& explorerIn, SceneSession& sessionIn) : explorer(&explorerIn), session(&sessionIn)
            {
                // room for the panel to show a whole scene: the engine finds widgets by their labels where they show
                ImGui::GetIO().DisplaySize = ImVec2(1280.f, 2000.f);
                engine = ImGuiTestEngine_CreateContext();
                auto& io = ImGuiTestEngine_GetIO(engine);
                io.ConfigRunSpeed = ImGuiTestRunSpeed_Fast;
                io.ConfigNoThrottle = true;
                // destroyed before the ImGui context, without settings to save
                io.ConfigSavedSettings = false;
                io.ConfigCaptureEnabled = false;
                io.ConfigMouseDrawCursor = false;
                ImGuiTestEngine_Start(engine, ImGui::GetCurrentContext());
            }

            ~PanelDriver()
            {
                ImGuiTestEngine_Stop(engine);
                ImGuiTestEngine_DestroyContext(engine);
            }

            PanelDriver(const PanelDriver&) = delete;
            PanelDriver& operator=(const PanelDriver&) = delete;

            // Runs the test (the panel as tall as the display); empty where it passed, else its log
            std::wstring run(const char* name, Test test)
            {
                current = std::move(test);
                auto* registered = IM_REGISTER_TEST(engine, "explorer", name);
                registered->UserData = this;
                registered->GuiFunc = [](ImGuiTestContext* ctx)
                {
                    static_cast<PanelDriver*>(ctx->Test->UserData)->drawPanel();
                };
                registered->TestFunc = [](ImGuiTestContext* ctx)
                {
                    ctx->WindowMove("//Scene (F5)", ImVec2(340.f, 10.f));
                    ctx->WindowResize("//Scene (F5)", ImVec2(480.f, 1980.f));
                    static_cast<PanelDriver*>(ctx->Test->UserData)->current(ctx);
                };
                ImGuiTestEngine_QueueTest(engine, registered);
                for (auto frame = 0; frame < MaxFrames && !ImGuiTestEngine_IsTestQueueEmpty(engine); ++frame)
                {
                    ImGui::GetIO().DeltaTime = 1.f / 60.f;
                    ImGui::NewFrame();
                    ImGui::Render();
                    ImGuiTestEngine_PostSwap(engine);
                }
                if (registered->Output.Status == ImGuiTestStatus_Success)
                {
                    return {};
                }
                // the end of the log, where it failed (the test executor shows a few thousand characters)
                constexpr auto ShownLog = std::size_t{1500};
                std::string_view log{registered->Output.Log.GetText()};
                const auto cut = log.size() > ShownLog;
                log = cut ? log.substr(log.size() - ShownLog) : log;
                return wide(name) + L" failed: "
                    + (log.empty() ? std::wstring{L"it didn't finish"} : (cut ? L"..." : L"") + wide(log));
            }

        private:
            static constexpr auto MaxFrames = 100000;

            SceneExplorer* explorer;
            SceneSession* session;
            ImGuiTestEngine* engine{};
            SceneExplorer::View view{compileCamera(CameraModel{}), static_cast<Float>(45)};
            Test current;

            void drawPanel()
            {
                auto open = true;
                const auto drawn = explorer->draw(*session, open, view);
                changes.scene |= drawn.scene;
                changes.camera |= drawn.camera;
                changes.sensor |= drawn.sensor;
                changes.display |= drawn.display;
                changes.lens |= drawn.lens;
                changes.pickFocus |= drawn.pickFocus;
            }
        };

        // A session whose work runs right away, counting the hand-overs
        struct CountedSession
        {
            raytracer::Scene scene = makeScene();
            raytracer::Resources resources;
            ASizeT handOvers{};
            SceneSession session{scene, resources, [this](const std::function<void()>& work)
            {
                ++handOvers;
                work();
            }};
        };

        // What to select of a list: all of a short one, the first and last ten of a long one (the Procedural scene's)
        std::vector<ASizeT> sampled(const ASizeT count)
        {
            std::vector<ASizeT> indices;
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                if (index < ASizeT{10} || index + ASizeT{10} >= count)
                {
                    indices.push_back(index);
                }
            }
            return indices;
        }
    }

    TEST_CLASS (SceneExplorerTest)
    {
        public
        :
        // Every catalog scene (but Meshes, which loads every mesh for 10 s) with each light and object selected: the
        // editors of all their kinds, materials and channel overrides draw, and drawing alone edits nothing
        TEST_METHOD(drawsEverySceneWithoutEditingIt)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            const auto catalog = sceneCatalog();
            for (auto index = Zero<ASizeT>(); index < catalog.size(); ++index)
            {
                const auto& entry = catalog[index];
                if (std::string_view{entry.id} == "meshes")
                {
                    continue;
                }
                auto scene = makeScene();
                raytracer::Resources resources;
                auto handOvers = Zero<ASizeT>();
                SceneSession session{scene, resources, [&handOvers](const std::function<void()>&) { ++handOvers; }};
                Assert::IsTrue(session.open(entry, static_cast<int>(index), true), wide(entry.id).c_str(), LINE_INFO());
                const auto model = session.model();

                auto changes = frames.draw(explorer, session);
                for (const auto light : sampled(model.lights.size()))
                {
                    session.selection = {SelectionKind::Light, light};
                    const auto drawn = frames.draw(explorer, session);
                    changes.scene |= drawn.scene;
                    changes.camera |= drawn.camera;
                }
                for (const auto object : sampled(model.objects.size()))
                {
                    session.selection = {SelectionKind::Object, object};
                    const auto drawn = frames.draw(explorer, session);
                    changes.scene |= drawn.scene;
                    changes.camera |= drawn.camera;
                }

                Assert::IsTrue(session.model() == model, wide(entry.id).c_str(), LINE_INFO());
                Assert::IsFalse(session.isDirty(), L"no edits", LINE_INFO());
                Assert::AreEqual(ASizeT{0}, handOvers, L"nothing committed", LINE_INFO());
                Assert::IsFalse(changes.scene || changes.camera, L"no changes reported", LINE_INFO());
            }
        }

        // The panel follows the session's edits between its frames: lights and objects of every kind added with the
        // panel showing them, duplicated and removed while selected, the scene reloaded
        TEST_METHOD(followsEditsBetweenFrames)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneSession session{scene, resources, [](const std::function<void()>& work) { work(); }};
            session.open(sceneCatalog()[0], 0, true);
            const auto original = session.model();
            frames.draw(explorer, session);

            for (const auto type :
                 {LightType::Point, LightType::Sphere, LightType::Box, LightType::Directional, LightType::Spot})
            {
                LightModel light;
                light.type = type;
                session.addLight(light);
                frames.draw(explorer, session);
            }
            for (const auto kind : {
                     FormKind::Sphere, FormKind::Box, FormKind::Plane, FormKind::Disc, FormKind::Cylinder,
                     FormKind::Cone, FormKind::Capsule, FormKind::RoundCone, FormKind::RoundBox,
                     FormKind::RoundedCylinder, FormKind::Torus, FormKind::CappedTorus, FormKind::Link,
                     FormKind::Pyramid, FormKind::Wedge, FormKind::TriangularPrism, FormKind::HexagonalPrism,
                     FormKind::Octahedron, FormKind::QuarticSphere, FormKind::Goursat, FormKind::Lathe, FormKind::Mesh,
                     FormKind::CSG, FormKind::CSGLayer, FormKind::TubePath, FormKind::Landscape,
                     FormKind::Tree
                 })
            {
                if (kind != FormKind::Plane)
                {
                    LightModel light;
                    light.type = LightType::Form;
                    light.form = FormModel::of(kind);
                    light.form.mesh = kind == FormKind::Mesh ? "box_frame" : "";
                    // (each rebuild makes the tree of its facets anew)
                    light.form.landscape.resolution = 16;
                    light.form.tree.branches.resize(1);
                    session.addLight(light);
                    frames.draw(explorer, session);
                    Assert::IsTrue(
                        session.lightInfo(session.selection.index).compiled, L"its glowing form", LINE_INFO()
                    );
                }
                ObjectModel object;
                object.form = FormModel::of(kind);
                object.form.mesh = kind == FormKind::Mesh ? "teapot" : "";
                object.form.landscape.resolution = 32;
                object.form.tree.branches.resize(1);
                object.material.type = MaterialType::Dielectric;
                object.material.channelOverride(MaterialChannel::Roughness) = ChannelModel::product({
                    ChannelModel::noiseOf(NoiseKind::Simplex, 3), ChannelModel::image("marble"),
                    ChannelModel::constant(Color::grey(Half<Float>()))
                });
                session.addObject(object);
                frames.draw(explorer, session);
                session.duplicateSelection();
                frames.draw(explorer, session);
            }
            const auto infos = session.objectInfos();
            Assert::AreEqual(session.model().objects.size(), infos.size(), L"compiled with the panel", LINE_INFO());
            Assert::IsTrue(std::ranges::all_of(infos, [](const auto& info) { return info.compiled; }),
                           L"every object in the scene", LINE_INFO());

            while (session.selection.kind != SelectionKind::None)
            {
                session.removeSelection();
                frames.draw(explorer, session);
            }
            session.selection = {SelectionKind::Light, 0};
            while (session.selection.kind == SelectionKind::Light)
            {
                session.removeSelection();
                frames.draw(explorer, session);
            }
            Assert::IsTrue(session.model().lights.empty(), L"every light removed", LINE_INFO());

            Assert::IsTrue(session.reload(), L"reloaded", LINE_INFO());
            frames.draw(explorer, session);
            Assert::IsFalse(session.isDirty(), L"the edits discarded", LINE_INFO());
            Assert::IsTrue(session.model() == original, L"the Cornell box as it was", LINE_INFO());
        }

        // A lens in the pinhole's place: its rows show with it, its edits compile nothing, and the button asks for a
        // click in the view
        TEST_METHOD(givesTheCameraALens)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("lens", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                const auto& camera = session.model().camera;
                IM_CHECK(!camera.lens.has_value());
                const auto node = ctx->ItemInfo("**/Camera").ID;
                IM_CHECK(node != 0);
                const auto fNumber = ctx->GetID("F-number/##value", node);
                IM_CHECK(!ctx->ItemExists(fNumber));
                ctx->ItemClick(ctx->GetID("Lens/##value", node));
                IM_CHECK(camera.lens.has_value());
                IM_CHECK(driver.changes.lens && !driver.changes.scene && !driver.changes.camera);
                IM_CHECK(session.isDirty());

                ctx->ItemInputValue(fNumber, 1.4f);
                IM_CHECK(camera.lens->fNumber == static_cast<Float>(1.4f));
                ctx->ItemInputValue(fNumber, -2.f);
                IM_CHECK(camera.lens->fNumber > Zero<Float>());

                // the focus: at the look-at point, or a distance that starts there
                const auto distance = ctx->GetID("Focus distance/##value", node);
                IM_CHECK(!ctx->ItemExists(distance));
                ctx->ItemClick(ctx->GetID("Focus/At the look-at point##value", node));
                IM_CHECK(camera.lens->focusDistance.has_value());
                IM_CHECK(*camera.lens->focusDistance == scenemodel::lookAtDistance(camera));
                ctx->ItemInputValue(distance, 2.5f);
                IM_CHECK(*camera.lens->focusDistance == static_cast<Float>(2.5));

                // blades: none, or at least three
                const auto number = ctx->GetID("Number/##value", node);
                IM_CHECK(!ctx->ItemExists(number));
                ctx->ItemClick(ctx->GetID("Blades/##value", node));
                IM_CHECK(camera.lens->blades == UInt_32{6});
                ctx->ItemInputValue(number, 1);
                IM_CHECK(camera.lens->blades == UInt_32{3});
                ctx->ItemInputValue(number, 7);
                IM_CHECK(camera.lens->blades == UInt_32{7});

                ctx->ItemInputValue(ctx->GetID("Sensor width/##value", node), 24.f);
                IM_CHECK(camera.lens->sensorWidth == static_cast<Float>(24));

                ctx->ItemClick(ctx->GetID("Diffraction/##value", node));
                IM_CHECK(!camera.lens->diffraction);

                ctx->ItemClick("**/Focus on a click");
                IM_CHECK(driver.changes.pickFocus);
                IM_CHECK(counted.handOvers == ASizeT{0}); // nothing to compile

                // the view gives the camera its place alone
                ctx->ItemClick("**/Use current view");
                IM_CHECK(camera.lens.has_value() && camera.lens->blades == UInt_32{7});

                ctx->ItemClick(ctx->GetID("Lens/##value", node));
                IM_CHECK(!camera.lens.has_value());
                IM_CHECK(!ctx->ItemExists(fNumber));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // What sees the scene: another sensor compiles nothing, and its palette shows only for a device of one signal
        TEST_METHOD(choosesTheCamerasSensor)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            PanelDriver driver{explorer, session};
            using raytracer::color::Palette;
            using raytracer::spectral::Sensor;

            const auto failure = driver.run("sensor", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                const auto& camera = session.model().camera;
                IM_CHECK(camera.sensor == Sensor::Observer);
                const auto node = ctx->ItemInfo("**/Camera").ID;
                IM_CHECK(node != 0);
                const auto palette = ctx->GetID("Palette/##value", node);
                IM_CHECK(!ctx->ItemExists(palette));
                ctx->ItemClick(ctx->GetID("Sensor/##value", node));
                ctx->ItemClick("//$FOCUSED/Infrared filter, 720 nm");
                IM_CHECK(camera.sensor == Sensor::Infrared);
                IM_CHECK(driver.changes.sensor && !driver.changes.display);
                ctx->ItemClick(palette);
                ctx->ItemClick("//$FOCUSED/Iron");
                IM_CHECK(camera.palette == Palette::Iron);
                IM_CHECK(driver.changes.display);
                ctx->ItemClick(ctx->GetID("Automatic gain/##value", node));
                IM_CHECK(camera.automaticGain);
                ctx->ItemClick(ctx->GetID("Sensor/##value", node));
                ctx->ItemClick("//$FOCUSED/Colour infrared camera");
                IM_CHECK(camera.sensor == Sensor::ColorInfrared);
                IM_CHECK(!ctx->ItemExists(palette));
                IM_CHECK(counted.handOvers == ASizeT{0}); // nothing to compile
                // the view gives the camera its place alone
                ctx->ItemClick("**/Use current view");
                IM_CHECK(camera.sensor == Sensor::ColorInfrared && camera.palette == Palette::Iron);
                IM_CHECK(camera.automaticGain);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());
        }

        // The device around an intensifier's or a thermal camera's sensor, each with its own rows, none for the others
        TEST_METHOD(editsTheDeviceAroundTheSensor)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            PanelDriver driver{explorer, session};
            using raytracer::spectral::Sensor;

            const auto failure = driver.run("device", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                const auto& camera = session.model().camera;
                const auto node = ctx->ItemInfo("**/Camera").ID;
                IM_CHECK(node != 0);
                const auto value = [&](const char* const label) { return ctx->GetID(label, node); };
                IM_CHECK(!ctx->ItemExists(value("Device's look/##value")));

                session.edit().camera.sensor = Sensor::GalliumArsenideIntensifier;
                (ctx->Yield)(2);
                IM_CHECK(!ctx->ItemExists(value("Signal to noise/##value")));
                IM_CHECK(!ctx->ItemExists(value("White at/##given")));
                ctx->ItemClick(value("Device's look/##value"));
                IM_CHECK(camera.device == scenemodel::DeviceModel{});
                IM_CHECK(driver.changes.display && !driver.changes.sensor);
                IM_CHECK(!ctx->ItemExists(value("Pixels/##value")));
                ctx->ItemInputValue(value("Signal to noise/##value"), 12.f);
                IM_CHECK(camera.device->signalToNoise == static_cast<Float>(12));
                ctx->ItemClick(value("Round image/##value"));
                IM_CHECK(!camera.device->roundWindow);
                IM_CHECK(counted.handOvers == 0);
                ctx->ItemClick(value("White at/##given"));
                IM_CHECK(session.model().heat.whiteIlluminance.has_value());
                IM_CHECK(counted.handOvers == 1);

                session.edit().camera.sensor = Sensor::Thermal;
                (ctx->Yield)(2);
                IM_CHECK(!ctx->ItemExists(value("Signal to noise/##value")));
                IM_CHECK(!ctx->ItemExists(value("White at/##given")));
                ctx->ItemInputValue(value("Pixels/##value"), 160.f);
                IM_CHECK(camera.device->pixels == static_cast<Float>(160));
                ctx->ItemClick(value("Device's look/##value"));
                IM_CHECK(!camera.device);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // What the eye doesn't see of a material shows its rows where the sensor sees it: the colour on the sensor's
        // side of the visible, for a thermal camera the emissivity and the temperatures instead
        TEST_METHOD(editsWhatTheSensorSeesBeyondTheVisible)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            session.selection = {SelectionKind::Object, 0};
            session.edit().objects[0].material.type = MaterialType::Matte;
            PanelDriver driver{explorer, session};
            using raytracer::spectral::Sensor;

            const auto failure = driver.run("beyond the visible", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                const auto& model = session.model();
                const auto& object = model.objects[0];
                const auto row = [&](const char* label) { return ctx->ItemInfo(label, ImGuiTestOpFlags_NoError).ID; };
                IM_CHECK(row("**/Near infrared/##given") == 0);
                IM_CHECK(row("**/Emissivity/##given") == 0);

                session.edit().camera.sensor = Sensor::Infrared;
                (ctx->Yield)(2); // (in parentheses: Yield is a macro of the Windows headers)
                IM_CHECK(row("**/Near infrared/##given") != 0);
                IM_CHECK(row("**/Ultraviolet/##given") == 0);
                ctx->ItemClick(row("**/Near infrared/##given"));
                IM_CHECK(object.material.beyondVisible.nearInfrared.has_value());

                session.edit().camera.sensor = Sensor::Thermal;
                (ctx->Yield)(2);
                IM_CHECK(row("**/Near infrared/##given") == 0);
                IM_CHECK(row("**/Automatic gain/##value") == 0);
                ctx->ItemClick(row("**/Emissivity/##given"));
                IM_CHECK(object.material.heat.emissivity.has_value());
                (ctx->Yield)(2);
                ctx->ItemClick(row("**/Heat passes/##value"));
                IM_CHECK(object.material.heat.refractionIndex.has_value());
                (ctx->Yield)(2);
                IM_CHECK(row("**/Emissivity/##given") == 0);
                ctx->ItemClick(row("**/Heat passes/##value"));
                IM_CHECK(!object.material.heat.refractionIndex.has_value());

                // what the object is made of, and how thick that is
                const auto node = ctx->ItemInfo("**/ceiling, white").ID;
                IM_CHECK(node != 0);
                ctx->ItemClick(ctx->GetID("Material/Substance/##value", node));
                ctx->ItemClick("//$FOCUSED/Concrete");
                IM_CHECK(object.material.heat.substance == scenemodel::Substance::Concrete);
                ctx->ItemClick(row("**/Thickness/##given"));
                // (it starts at the substance's: solid)
                IM_CHECK(object.material.heat.thickness == static_cast<Float>(0));
                ctx->ItemInputValue(row("**/Thickness/##value"), 40.f);
                IM_CHECK(object.material.heat.thickness == static_cast<Float>(40));
                ctx->ItemClick(row("**/Thickness/##given"));
                IM_CHECK(!object.material.heat.thickness.has_value());

                IM_CHECK(row("**/Conductance/##given") == 0);
                ctx->ItemClick(row("**/Temperature/##given"));
                IM_CHECK(object.temperature.celsius.has_value());
                (ctx->Yield)(2);
                ctx->ItemClick(row("**/Conductance/##given"));
                IM_CHECK(object.temperature.conductance.has_value());
                ctx->ItemClick(row("**/Temperature map/##value"));
                IM_CHECK(object.temperature.pattern.has_value());
                IM_CHECK(row("**/Own temperature/##value") == 0);

                ctx->ItemClick(row("**/Open sky/##given"));
                IM_CHECK(model.heat.sky.has_value());
                ctx->ItemInputValue(row("**/Wind/##value"), 3.f);
                IM_CHECK(model.heat.wind == static_cast<Float>(3));
                ctx->ItemClick(row("**/White at/##given"));
                IM_CHECK(model.heat.whiteIlluminance == static_cast<Float>(500));
                ctx->ItemInputValue(row("**/Air/##value"), 5.f);
                IM_CHECK(model.heat.air == static_cast<Float>(5));
                ctx->ItemInputValue(row("**/Units per metre/##value"), 2.5f);
                IM_CHECK(model.heat.unitsPerMeter == static_cast<Float>(2.5));
                ctx->ItemInputValue(row("**/Humidity/##value"), 80.f);
                IM_CHECK(model.heat.humidity == static_cast<Float>(80));
                IM_CHECK(row("**/Daily range/##value") == 0);
                ctx->ItemClick(row("**/Air pressure/##given"));
                IM_CHECK(model.heat.pressure == HeatModel::EarthsPressure);
                ctx->ItemInputValue(row("**/Air pressure/##value"), 0.f);
                IM_CHECK(model.heat.pressure == Zero<Float>());
                (ctx->Yield)(2);
                IM_CHECK(row("**/Wind/##value") == 0 && row("**/Humidity/##value") == 0);
                IM_CHECK(row("**/Air/##value") != 0);
                ctx->ItemClick(row("**/Air pressure/##given"));
                IM_CHECK(!model.heat.pressure.has_value());

                driver.changes = {};
                ctx->ItemClick(row("**/Temperatures/Automatic##value"));
                // (what the image shows: here none, a range around the air)
                IM_CHECK(model.camera.temperatureRange.has_value());
                IM_CHECK(driver.changes.display && !driver.changes.scene);
                ctx->ItemInputValue(row("**/Warmest/##value"), 100.f);
                IM_CHECK(y(*model.camera.temperatureRange) == static_cast<Float>(100));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // With a thermal camera: a lamp's efficacy and temperature, what they are where they aren't given as readouts,
        // a glowing material's efficacy and the fog's droplets
        TEST_METHOD(editsWhatWarmsTheScene)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            session.selection = {SelectionKind::Light, 0};
            session.edit().fogs.emplace_back();
            PanelDriver driver{explorer, session};
            using raytracer::spectral::Sensor;

            const auto failure = driver.run("what warms the scene", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                const auto& model = session.model();
                const auto& light = model.lights[0];
                const auto row = [&](const char* label) { return ctx->ItemInfo(label, ImGuiTestOpFlags_NoError).ID; };
                ctx->ItemOpen("**/###fog");
                IM_CHECK(row("**/Efficacy/##given") == 0);
                IM_CHECK(row("**/Droplets/##value") == 0);

                session.edit().camera.sensor = Sensor::Thermal;
                (ctx->Yield)(2);
                ctx->ItemInputValue(row("**/Droplets/##value"), 2.f);
                IM_CHECK(model.fogs[0].dropletSize == static_cast<Float>(2));
                ctx->ItemClick(row("**/Efficacy/##given"));
                // (it starts at what the lamp has: nothing changes by the tick)
                IM_CHECK(light.efficacy == scenemodel::lampEfficacy(light.color));
                ctx->ItemInputValue(row("**/Efficacy/##value"), 20.f);
                IM_CHECK(light.efficacy == static_cast<Float>(20));
                ctx->ItemClick(row("**/Temperature/##given"));
                IM_CHECK(light.temperature.has_value());
                ctx->ItemInputValue(row("**/Temperature/##value"), 80.f);
                IM_CHECK(light.temperature == static_cast<Float>(80));

                // a directional light has no lamp in the scene
                session.edit().lights[0].type = LightType::Directional;
                (ctx->Yield)(2);
                IM_CHECK(row("**/Efficacy/##given") == 0);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // The buttons: Add light and Add object with their menus, Duplicate, Delete
        TEST_METHOD(clicksTheEditButtons)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto lights = session.model().lights.size();
            const auto objects = session.model().objects.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("edit buttons", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Sphere");
                IM_CHECK(session.model().lights.size() == lights + 1);
                IM_CHECK(session.model().lights.back().type == LightType::Sphere);
                IM_CHECK((session.selection == SceneSelection{SelectionKind::Light, lights}));

                ctx->ItemClick("Duplicate");
                IM_CHECK(session.model().lights.size() == lights + 2);
                IM_CHECK(session.model().lights.back().name == "sphere light copy");
                ctx->ItemClick("Delete");
                ctx->ItemClick("Delete");
                IM_CHECK(session.model().lights.size() == lights);

                ctx->ItemClick("Add object");
                ctx->ItemClick("//$FOCUSED/Mesh");
                IM_CHECK(session.model().objects.size() == objects + 1);
                IM_CHECK(session.model().objects.back().form.kind == FormKind::Mesh);
                IM_CHECK(session.model().objects.back().form.mesh == "teapot");
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(driver.changes.scene, L"changes reported", LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());
            Assert::AreEqual(lights, session.statistics().lights, L"compiled lights", LINE_INFO());
            Assert::AreEqual(objects + 1, session.objectInfos().size(), L"compiled objects", LINE_INFO());
        }

        // A light's editors: its name typed, a drag, a value typed into a drag, the colour space's and the type's
        // combos, a slider, a checkbox
        TEST_METHOD(editsALightThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("light editors", [&](ImGuiTestContext* ctx)
            {
                const auto light = [&]() -> const LightModel& { return session.model().lights[index]; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Sphere");
                IM_CHECK(session.model().lights.size() == index + 1);
                // the new light's node, open: its rows are its children
                const auto node = ctx->ItemInfo("**/sphere light").ID;
                IM_CHECK(node != 0);

                ctx->ItemInputValue(ctx->GetID("Name/##value", node), "probe");
                IM_CHECK(light().name == "probe");

                const auto radius = light().radius;
                ctx->ItemDragWithDelta(ctx->GetID("Radius/##value", node), ImVec2(50.f, 0.f));
                IM_CHECK(light().radius > radius);

                ctx->ItemInputValue(ctx->GetID("Brightness/##value", node), 2.5f);
                IM_CHECK(light().brightness == static_cast<Float>(2.5));

                ctx->ItemClick(ctx->GetID("Colour/##space", node));
                ctx->ItemClick("//$FOCUSED/$$5/Blackbody");
                IM_CHECK(light().color.space == ColorSpace::Blackbody);
                ctx->ItemInputValue(ctx->GetID("Colour/##temperature", node), 3200.f);
                IM_CHECK(std::abs(light().color.values[0] - static_cast<Float>(3200)) < One<Float>());

                // a measured spectrum: a file picked by its label, then its curve edited with the mouse (pressed at
                // 420 nm a quarter up, dragged to 620 nm three quarters up): the values along the way, the scene's own
                ctx->ItemClick(ctx->GetID("Colour/##space", node));
                // the combo's list draws the items it shows (a clipper): the last ones after a scroll
                ctx->ScrollToBottom("//$FOCUSED");
                ctx->ItemClick("//$FOCUSED/$$10/Spectrum");
                IM_CHECK(light().color.space == ColorSpace::Spectrum);
                ctx->ItemClick(ctx->GetID("Colour/##file", node));
                IM_CHECK(ctx->ItemInfo("//$FOCUSED/TCS09 strong red###cie-tcs09").ID != 0);
                ctx->ItemClick("//$FOCUSED/###cie-tcs09");
                IM_CHECK(light().color.spectrum && light().color.spectrum->file == "cie-tcs09");
                const auto measured = light().color.spectrum->values;
                // in view first, as the clicks above scroll to their items
                const auto curveId = ctx->GetID("Colour/##curve", node);
                ctx->ScrollToItemY(curveId);
                const auto curve = ctx->ItemInfo(curveId).RectFull;
                const auto at = [&curve](const float share, const float level)
                {
                    return ImVec2(curve.Min.x + share * curve.GetWidth(), curve.Max.y - level * curve.GetHeight());
                };
                ctx->MouseMoveToPos(at(0.1f, 0.25f));
                IM_CHECK(ctx->UiContext->HoveredId == curveId);
                ctx->MouseDown();
                IM_CHECK(ctx->UiContext->ActiveId == curveId);
                ctx->MouseMoveToPos(at(0.6f, 0.75f));
                ctx->MouseUp();
                const auto& edited = *light().color.spectrum;
                IM_CHECK(edited.file.empty());
                const auto about = [&edited](const ASizeT index, const Float value)
                {
                    return std::abs(edited.values[index] - value) < static_cast<Float>(0.02);
                };
                // the values from 360 nm every 5 nm
                IM_CHECK(about(12, static_cast<Float>(0.25)));
                IM_CHECK(about(32, Half<Float>()));
                IM_CHECK(about(52, static_cast<Float>(0.75)));
                IM_CHECK(edited.values[80] == measured[80]);
                IM_CHECK(edited.values[11] == measured[11]);

                // a measured emission: the spectrum's light (D65 through it) as the scene's own, then a file of
                // data/emissions picked by its label
                ctx->ItemClick(ctx->GetID("Colour/##space", node));
                ctx->ScrollToBottom("//$FOCUSED");
                ctx->ItemClick("//$FOCUSED/$$11/Emission");
                IM_CHECK(light().color.space == ColorSpace::Emission);
                IM_CHECK(light().color.spectrum && light().color.spectrum->file.empty());
                ctx->ItemClick(ctx->GetID("Colour/##file", node));
                IM_CHECK(ctx->ItemInfo("//$FOCUSED/D50 daylight, about 5000 K###cie-d50").ID != 0);
                ctx->ItemClick("//$FOCUSED/###cie-d50");
                IM_CHECK(light().color.spectrum && light().color.spectrum->file == "cie-d50");

                // a parametric emission: a band to start with, its peak typed, an edge added, the band removed
                ctx->ItemClick(ctx->GetID("Colour/##file", node));
                ctx->ItemClick("//$FOCUSED/Bands and edges");
                const auto shape = [&]() -> const SpectrumShape& { return *light().color.spectrum->shape; };
                IM_CHECK(light().color.spectrum && light().color.spectrum->shape);
                IM_CHECK(shape().bands.size() == 1 && shape().edges.empty());
                ctx->ItemInputValue(ctx->GetID("Colour/$$0/##band/$$0", node), 610.f);
                IM_CHECK(shape().bands[0].peak == static_cast<Float>(610));
                IM_CHECK(light().color.spectrum->values[230] > light().color.spectrum->values[170]);
                ctx->ItemClick(ctx->GetID("Colour/Add edge", node));
                IM_CHECK(shape().edges.size() == 1);
                ctx->ItemClick(ctx->GetID("Colour/$$0/Remove", node));
                IM_CHECK(shape().bands.empty() && shape().edges.size() == 1);

                ctx->ItemClick(ctx->GetID("Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Box");
                IM_CHECK(light().type == LightType::Box);
                const auto faces = light().emittingFaces;
                ctx->ItemClick(ctx->GetID("Glowing faces/+y", node));
                IM_CHECK((light().emittingFaces ^ faces) == LightModel::faceBit(1, true));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::AreEqual(std::string{"probe"}, session.model().lights[index].name, L"the name", LINE_INFO());
            Assert::AreEqual(index + 1, session.statistics().lights, L"compiled", LINE_INFO());
        }

        // A form light: from the menu, its form's kind and proportion, its scale; a sphere light turned into one
        // A typed value (Ctrl + click) stays within its row's bounds, a drag's, a slider's and a vector's alike: what
        // lies beyond them the reader of scene files refuses, so the scene that was saved didn't open again. An angle
        // without a domain takes any number
        TEST_METHOD(keepsTypedValuesWithinTheirBounds)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("typed values", [&](ImGuiTestContext* ctx)
            {
                const auto light = [&]() -> const LightModel& { return session.model().lights[index]; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Sphere");
                const auto node = ctx->ItemInfo("**/sphere light").ID;
                IM_CHECK(node != 0);
                ctx->ItemInputValue(ctx->GetID("Brightness/##value", node), -1.f);
                IM_CHECK(light().brightness == Zero<Float>());
                ctx->ItemInputValue(ctx->GetID("Radius/##value", node), -2.f);
                IM_CHECK(light().radius > Zero<Float>());

                const auto camera = ctx->ItemInfo("**/Camera").ID;
                IM_CHECK(camera != 0);
                ctx->ItemInputValue(ctx->GetID("Field of view/##value", camera), 500.f);
                IM_CHECK(session.model().camera.fieldOfView < static_cast<Float>(180));
                ctx->ItemInputValue(ctx->GetID("Field of view/##value", camera), 150.f);
                IM_CHECK(session.model().camera.fieldOfView == static_cast<Float>(150));

                // (a box light's size, three values in a row; its rotation has no bounds)
                ctx->ItemClick(ctx->GetID("Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Box");
                IM_CHECK(light().type == LightType::Box);
                ctx->ItemInputValue(ctx->GetID("Size/##value/$$0", node), -3.f);
                IM_CHECK(x(light().size) == Zero<Float>());
                ctx->ItemInputValue(ctx->GetID("Rotation (deg)/##value/$$0", node), 725.f);
                IM_CHECK(x(light().rotation) == static_cast<Float>(725));

                // what was typed reads back
                IM_CHECK(scenemodel::readSceneJson(scenemodel::writeSceneJson(session.model())).has_value());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        TEST_METHOD(editsAFormLightThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("form light editors", [&](ImGuiTestContext* ctx)
            {
                const auto light = [&]() -> const LightModel& { return session.model().lights[index]; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Form");
                IM_CHECK(session.model().lights.size() == index + 1);
                IM_CHECK(light().type == LightType::Form);
                IM_CHECK(light().form.kind == FormKind::Torus);
                const auto node = ctx->ItemInfo("**/form light").ID;
                IM_CHECK(node != 0);

                ctx->ItemInputValue(ctx->GetID("Form/Tube radius/##value", node), 0.2f);
                IM_CHECK(light().form.tubeRadius == static_cast<Float>(0.2f)); // the typed float
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                IM_CHECK(!ctx->ItemExists("//$FOCUSED/Plane"));
                ctx->ItemClick("//$FOCUSED/Capsule");
                IM_CHECK(light().form.kind == FormKind::Capsule);
                const auto scale = light().scale[0];
                ctx->ItemDragWithDelta(ctx->GetID("Scale/##value/$$0", node), ImVec2(50.f, 0.f));
                IM_CHECK(light().scale[0] > scale);
                // its glow falls off towards its edge, by any exponent from 0 on
                IM_CHECK(light().falloff == Zero<Float>());
                ctx->ItemInputValue(ctx->GetID("Falloff/##value", node), 2.5f);
                IM_CHECK(light().falloff == static_cast<Float>(2.5));
                ctx->ItemInputValue(ctx->GetID("Falloff/##value", node), -1.f);
                IM_CHECK(light().falloff == Zero<Float>());

                // a sphere light takes its shape along; its glow is even
                ctx->ItemClick(ctx->GetID("Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Sphere");
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Falloff/##value", node)));
                const auto radius = light().radius;
                ctx->ItemClick(ctx->GetID("Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Form");
                IM_CHECK(light().form.kind == FormKind::Sphere);
                IM_CHECK(light().scale[1] == radius);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.lightInfo(index).compiled, L"its glowing form", LINE_INFO());
        }

        // A photometric light's opening: none, the file's at a scale, a rectangle of a size; only the rows that count
        TEST_METHOD(editsAPhotometricLightsOpeningThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("photometric opening", [&](ImGuiTestContext* ctx)
            {
                const auto light = [&]() -> const LightModel& { return session.model().lights[index]; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Photometric");
                IM_CHECK(session.model().lights.size() == index + 1);
                IM_CHECK(light().type == LightType::Photometric);
                const auto node = ctx->ItemInfo("**/photometric light").ID;
                IM_CHECK(node != 0);
                // a point: no size and no scale
                IM_CHECK(light().opening.kind == PhotometricOpeningKind::Point);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Opening size/##value/$$0", node)));
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Units per metre/##value", node)));

                // its file's: the scene's units per metre
                ctx->ItemClick(ctx->GetID("Opening/##value", node));
                ctx->ItemClick("//$FOCUSED/The profile's");
                IM_CHECK(light().opening.kind == PhotometricOpeningKind::Profile);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Opening size/##value/$$0", node)));
                ctx->ItemInputValue(ctx->GetID("Units per metre/##value", node), 100.f);
                IM_CHECK(light().opening.scale == static_cast<Float>(100));
                ctx->ItemInputValue(ctx->GetID("Units per metre/##value", node), -1.f);
                IM_CHECK(light().opening.scale > Zero<Float>());

                // a rectangle of the scene's: its size along u and v, above 0
                ctx->ItemClick(ctx->GetID("Opening/##value", node));
                ctx->ItemClick("//$FOCUSED/Rectangle");
                IM_CHECK(light().opening.kind == PhotometricOpeningKind::Rectangle);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Units per metre/##value", node)));
                ctx->ItemInputValue(ctx->GetID("Opening size/##value/$$0", node), 0.5f);
                ctx->ItemInputValue(ctx->GetID("Opening size/##value/$$1", node), 0.25f);
                IM_CHECK(light().opening.size[0] == Half<Float>());
                IM_CHECK(light().opening.size[1] == static_cast<Float>(0.25));
                ctx->ItemInputValue(ctx->GetID("Opening size/##value/$$1", node), -1.f);
                IM_CHECK(light().opening.size[1] > Zero<Float>());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.lightInfo(index).compiled, L"its glowing opening", LINE_INFO());
            Assert::IsTrue(session.lightInfo(index).profile != nullptr, L"its profile for the notes", LINE_INFO());
        }

        // A spot's beam and field angles typed in, without and with a lens: the sizes follow them
        TEST_METHOD(editsASpotsAnglesThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("spot angles", [&](ImGuiTestContext* ctx)
            {
                const auto light = [&]() -> const LightModel& { return session.model().lights[index]; };
                const auto halfTangent = [](const Float degrees)
                {
                    return std::tan(degrees * Pi<Float>() / static_cast<Float>(360));
                };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Spot");
                IM_CHECK(session.model().lights.size() == index + 1);
                const auto node = ctx->ItemInfo("**/spot light").ID;
                IM_CHECK(node != 0);

                // the emitter L (tan field - tan beam) / 2, the shutter L (tan field + tan beam) / 2
                ctx->ItemInputValue(ctx->GetID("Beam, field/##value/$$1", node), 60.f);
                ctx->ItemInputValue(ctx->GetID("Beam, field/##value/$$0", node), 30.f);
                const auto length = light().spot.length;
                auto sum = halfTangent(static_cast<Float>(60)) + halfTangent(static_cast<Float>(30));
                auto difference = halfTangent(static_cast<Float>(60)) - halfTangent(static_cast<Float>(30));
                IM_CHECK(
                    std::abs(light().spot.shutter.radius - Half<Float>() * length * sum) < static_cast<Float>(1e-5)
                );
                IM_CHECK(
                    std::abs(light().spot.emitter.radius - Half<Float>() * length * difference)
                    < static_cast<Float>(1e-5)
                );

                // through a lens the emitter L (tan field + tan beam) / 2, the shutter's share L (tan field - tan beam)
                // / 2
                ctx->ItemClick(ctx->GetID("Lens/##value", node));
                IM_CHECK(light().spot.focus.has_value());
                ctx->ItemInputValue(ctx->GetID("Beam, field/##value/$$1", node), 20.f);
                ctx->ItemInputValue(ctx->GetID("Beam, field/##value/$$0", node), 18.f);
                sum = halfTangent(static_cast<Float>(20)) + halfTangent(static_cast<Float>(18));
                difference = halfTangent(static_cast<Float>(20)) - halfTangent(static_cast<Float>(18));
                IM_CHECK(
                    std::abs(light().spot.emitter.radius - Half<Float>() * length * sum) < static_cast<Float>(1e-5)
                );
                IM_CHECK(
                    std::abs(light().spot.shutter.radius - Half<Float>() * *light().spot.focus * difference)
                    < static_cast<Float>(1e-4)
                );

                // tilted, the notes tell where the beam goes to each side; typing into the tilt keeps the panel whole
                ctx->ItemInputValue(ctx->GetID("Tilt (deg)/##value/$$0", node), 5.f);
                IM_CHECK(light().spot.tilt[0] == static_cast<Float>(5));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // An object selected by a click on its node, its editors: a drag, the form's and the material's combos
        TEST_METHOD(editsAnObjectThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto& objects = session.model().objects;
            const auto found = std::ranges::find(objects, std::string{"glass teapot"}, &ObjectModel::name);
            Assert::IsTrue(found != objects.end(), L"the Cornell box's teapot", LINE_INFO());
            const auto index = static_cast<ASizeT>(found - objects.begin());
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("object editors", [&](ImGuiTestContext* ctx)
            {
                const auto object = [&]() -> const ObjectModel& { return session.model().objects[index]; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/glass teapot");
                IM_CHECK((session.selection == SceneSelection{SelectionKind::Object, index}));
                const auto node = ctx->ItemInfo("**/glass teapot").ID;
                IM_CHECK(node != 0);

                const auto fit = object().form.fit;
                ctx->ItemDragWithDelta(ctx->GetID("Form/Fitted to/##value", node), ImVec2(40.f, 0.f));
                IM_CHECK(object().form.fit > fit);

                // the glass disperses: a named glass's index in place of the ior's drag, an Abbe number's drag
                const auto iorRow = ctx->GetID("Material/Index of refraction/##value", node);
                const auto abbeRow = ctx->GetID("Material/Abbe number/##value", node);
                IM_CHECK(ctx->ItemInfo(iorRow, ImGuiTestOpFlags_NoError).ID != 0);
                ctx->ItemClick(ctx->GetID("Material/Dispersion/##value", node));
                ctx->ItemClick("//$FOCUSED/Dense flint SF11");
                IM_CHECK(object().material.glass == raytracer::spectral::Glass::SF11);
                IM_CHECK(
                    object().material.ior == raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::SF11)
                );
                (ctx->Yield)(3);
                IM_CHECK(ctx->ItemInfo(iorRow, ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemClick(ctx->GetID("Material/Dispersion/##value", node));
                ctx->ItemClick("//$FOCUSED/By its Abbe number");
                IM_CHECK(!object().material.glass.has_value());
                IM_CHECK(object().material.abbeNumber
                         == raytracer::spectral::Dispersion::abbeNumberOf(raytracer::spectral::Glass::SF11));
                ctx->ItemInputValue(abbeRow, 40.f);
                IM_CHECK(object().material.abbeNumber == static_cast<Float>(40));
                // the index and the Abbe number keep every visible index above 0: down to 0.05 and 0.22 here
                ctx->ItemInputValue(iorRow, 0.001f);
                IM_CHECK(object().material.ior > Zero<Float>() && object().material.dispersion().disperses());
                ctx->ItemInputValue(iorRow, 1.5f);
                ctx->ItemInputValue(abbeRow, 0.f);
                IM_CHECK(object().material.abbeNumber > Zero<Float>() && object().material.dispersion().disperses());
                IM_CHECK(object().material.abbeNumber < static_cast<Float>(0.23));
                ctx->ItemInputValue(iorRow, 3.f);
                IM_CHECK(object().material.ior < static_cast<Float>(3) && object().material.dispersion().disperses());
                ctx->ItemInputValue(abbeRow, 40.f);
                ctx->ItemClick(ctx->GetID("Material/Dispersion/##value", node));
                ctx->ItemClick("//$FOCUSED/None");
                IM_CHECK(object().material.abbeNumber == Zero<Float>());
                (ctx->Yield)(3);
                IM_CHECK(ctx->ItemInfo(abbeRow, ImGuiTestOpFlags_NoError).ID == 0);

                ctx->ItemClick(ctx->GetID("Material/Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Metal");
                IM_CHECK(object().material.type == MaterialType::Metal);
                // a measured metal in place of the colour, whose row goes
                const auto colourRow = ctx->GetID("Material/Reflectance (F0)/##space", node);
                IM_CHECK(ctx->ItemInfo(colourRow, ImGuiTestOpFlags_NoError).ID != 0);
                ctx->ItemClick(ctx->GetID("Material/Metal/##value", node));
                ctx->ItemClick("//$FOCUSED/Gold");
                IM_CHECK(object().material.metal == raytracer::spectral::Metal::Au);
                // (the engine keeps an item's info for two frames after it was drawn last; Yield is a Windows macro)
                (ctx->Yield)(3);
                IM_CHECK(ctx->ItemInfo(colourRow, ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemClick(ctx->GetID("Material/Metal/##value", node));
                ctx->ItemClick("//$FOCUSED/By its colour");
                IM_CHECK(!object().material.metal.has_value());

                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Link");
                IM_CHECK(object().form.kind == FormKind::Link);
                IM_CHECK(object().form.tubeRadius == FormModel::of(FormKind::Link).tubeRadius);

                // typed values stay in the parameter's range
                ctx->ItemInputValue(ctx->GetID("Form/Tube radius/##value", node), 3.f);
                IM_CHECK(object().form.tubeRadius == Half<Float>());
                ctx->ItemInputValue(ctx->GetID("Form/Width/##value", node), 1.5f);
                IM_CHECK(object().form.width == OneHalf<Float>());

                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Goursat");
                ctx->ItemInputValue(ctx->GetID("Form/Hollowness/##value", node), 2.f);
                IM_CHECK(object().form.kind == FormKind::Goursat);
                IM_CHECK(object().form.hollowness == raytracer::Goursat::MaxHollowness);

                // a lathe: its profile's points typed, added and removed (radii at least 0), its smoothing
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Lathe");
                IM_CHECK(object().form.kind == FormKind::Lathe);
                IM_CHECK(sameProfile(object().form.profile, FormModel::of(FormKind::Lathe).profile));
                const auto profile = [&](const std::string& path)
                {
                    return ctx->GetID(("Form/Profile/###list/" + path).c_str(), node);
                };
                ctx->ItemInputValue(profile("Point 2/##value/$$0"), -1.f);
                IM_CHECK(x(object().form.profile[1]) == Zero<Float>());
                ctx->ItemInputValue(profile("Point 2/##value/$$1"), -0.5f);
                IM_CHECK(y(object().form.profile[1]) == static_cast<Float>(-0.5f));
                const auto points = object().form.profile.size();
                ctx->ItemClick(profile("Add point"));
                IM_CHECK(object().form.profile.size() == points + 1);
                ctx->ItemClick(profile("Point 1/Remove"));
                IM_CHECK(object().form.profile.size() == points);
                IM_CHECK(x(object().form.profile[0]) == Zero<Float>());
                ctx->ItemInputValue(ctx->GetID("Form/Smoothing (deg)/##value", node), 200.f);
                IM_CHECK(object().form.smoothing == static_cast<Float>(180));
                IM_CHECK(session.objectInfo(index).compiled);

                // a CSG form: its operation, its operands' forms and placements
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/CSG");
                IM_CHECK(object().form.kind == FormKind::CSG);
                IM_CHECK(object().form.operands == FormModel::of(FormKind::CSG).operands);
                ctx->ItemClick(ctx->GetID("Form/Operation/##value", node));
                ctx->ItemClick("//$FOCUSED/Intersection");
                IM_CHECK(object().form.operation == raytracer::CSGOperation::Intersection);
                ctx->ItemClick(ctx->GetID("Form/Second operand/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Torus");
                IM_CHECK(object().form.operands[1].form.kind == FormKind::Torus);
                ctx->ItemInputValue(ctx->GetID("Form/Second operand/Tube radius/##value", node), 0.1f);
                IM_CHECK(object().form.operands[1].form.tubeRadius == static_cast<Float>(0.1f));
                ctx->ItemClick(ctx->GetID("Form/Second operand/Placement/Placed by/##value", node));
                ctx->ItemClick("//$FOCUSED/Its bottom");
                IM_CHECK(object().form.operands[1].placement.anchor == Anchor::Bottom);
                IM_CHECK(session.objectInfo(index).compiled);
                // a disc isn't a solid; a mesh is one where it is closed, the bunny to start with, 2 across
                ctx->ItemClick(ctx->GetID("Form/First operand/Kind/##value", node));
                IM_CHECK(ctx->ItemInfo("//$FOCUSED/Disc", ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemClick("//$FOCUSED/Mesh");
                IM_CHECK(object().form.operands[0].form.kind == FormKind::Mesh);
                IM_CHECK(object().form.operands[0].form.mesh == "bunny_low");
                IM_CHECK(object().form.operands[0].form.fit == Two<Float>());
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemDragWithDelta(ctx->GetID("Form/First operand/Fitted to/##value", node), ImVec2(40.f, 0.f));
                IM_CHECK(object().form.operands[0].form.fit > Two<Float>());
                ctx->ItemClick(ctx->GetID("Form/First operand/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Box");
                IM_CHECK(object().form.operands[0].form.kind == FormKind::Box);
                // an operand's own material starts from the object's
                ctx->ItemClick(ctx->GetID("Form/Second operand/Own material/##value", node));
                IM_CHECK(object().form.operands[1].material == object().material);
                ctx->ItemClick(ctx->GetID("Form/Second operand/Material/Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Plastic");
                IM_CHECK(object().form.operands[1].material->type == MaterialType::Plastic);
                IM_CHECK(object().material.type == MaterialType::Metal);
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemClick(ctx->GetID("Form/Second operand/Own material/##value", node));
                IM_CHECK(!object().form.operands[1].material);

                // a CSG layer: its positives and cutouts, each on its grid, added and removed
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/CSG layer");
                IM_CHECK(object().form.kind == FormKind::CSGLayer);
                IM_CHECK(object().form.operands == FormModel::of(FormKind::CSGLayer).operands);
                IM_CHECK(object().form.cutouts == FormModel::of(FormKind::CSGLayer).cutouts);
                IM_CHECK(session.objectInfo(index).compiled);
                const auto cutout = [&](const std::string& path)
                {
                    return ctx->GetID(("Form/Cutouts/###list/$$0/###operand/" + path).c_str(), node);
                };
                ctx->ItemInputValue(cutout("Count/##value/$$1"), 3);
                IM_CHECK(object().form.cutouts[0].count[1] == 3);
                ctx->ItemInputValue(cutout("Count/##value/$$0"), 0);
                IM_CHECK(object().form.cutouts[0].count[0] == 1);
                ctx->ItemInputValue(cutout("Spacing/##value/$$1"), 0.25f);
                IM_CHECK(object().form.cutouts[0].spacing[1] == static_cast<Float>(0.25f));
                // finite solids: not a plane or a disc; a closed mesh
                ctx->ItemClick(cutout("Kind/##value"));
                IM_CHECK(ctx->ItemInfo("//$FOCUSED/Plane", ImGuiTestOpFlags_NoError).ID == 0);
                IM_CHECK(ctx->ItemInfo("//$FOCUSED/Disc", ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemClick("//$FOCUSED/Mesh");
                IM_CHECK(object().form.cutouts[0].form.mesh == "bunny_low");
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemClick(cutout("Kind/##value"));
                ctx->ItemClick("//$FOCUSED/Sphere");
                IM_CHECK(object().form.cutouts[0].form.kind == FormKind::Sphere);
                ctx->ItemClick(ctx->GetID("Form/Cutouts/###list/Add cutout", node));
                IM_CHECK(object().form.cutouts.size() == 2);
                IM_CHECK(object().form.cutouts[1] == FormModel::of(FormKind::CSGLayer).cutouts[0]);
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemClick(ctx->GetID("Form/Positives/###list/$$0/###operand/Remove", node));
                IM_CHECK(object().form.operands.empty());
                IM_CHECK(!session.objectInfo(index).compiled);
                ctx->ItemClick(ctx->GetID("Form/Positives/###list/Add positive", node));
                IM_CHECK(object().form.operands == FormModel::of(FormKind::CSGLayer).operands);
                IM_CHECK(session.objectInfo(index).compiled);
                // another kind and back: the layer's operands are kept for it
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Torus");
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/CSG layer");
                IM_CHECK(object().form.cutouts.size() == 2);
                IM_CHECK(object().form.cutouts[0].count[1] == 3);
                // a CSG form takes the default operands, not the layer's
                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/CSG");
                IM_CHECK(object().form.operands == FormModel::of(FormKind::CSG).operands);
                IM_CHECK(object().form.cutouts.empty());

                ctx->ItemClick(ctx->GetID("Form/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Sphere");
                IM_CHECK(object().form.kind == FormKind::Sphere);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::AreEqual(ASizeT{0}, session.statistics().faces, L"no mesh left in the scene", LINE_INFO());
        }

        // An OBJ mesh's materials: listed by their names as the file describes them, replaced by a material of the
        // scene's that starts from the file's, edited, and the file's again
        TEST_METHOD(replacesAMeshFilesMaterialThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel ottoman;
            ottoman.name = "ottoman";
            ottoman.form = FormModel::of(FormKind::Mesh);
            ottoman.form.mesh = "ottoman_01.obj";
            ottoman.form.fit = Half<Float>();
            session.addObject(ottoman);
            const auto index = session.model().objects.size() - 1;
            const auto info = session.objectInfo(index);
            Assert::AreEqual(One<ASizeT>(), info.meshMaterials.size(), L"the file's material", LINE_INFO());
            Assert::AreEqual(std::string{"Ottoman_01"}, info.meshMaterials[0].name, L"by its name", LINE_INFO());
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a mesh file's materials", [&](ImGuiTestContext* ctx)
            {
                const auto replacements = [&]() -> const std::vector<MeshMaterialModel>&
                {
                    return session.model().objects[index].meshMaterials;
                };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/ottoman");
                const auto node = ctx->ItemInfo("**/ottoman").ID;
                IM_CHECK(node != 0);
                IM_CHECK(replacements().empty());

                // as the file describes it: its values shown, disabled
                ctx->ItemOpen(ctx->GetID("File's materials/Ottoman_01", node));
                const auto roughnessDisabled = [&]
                {
                    const auto item = ctx->ItemInfo(
                        ctx->GetID("File's materials/Ottoman_01/Roughness/##value", node), ImGuiTestOpFlags_NoError
                    );
                    return item.ID != 0 && (item.ItemFlags & ImGuiItemFlags_Disabled) != 0;
                };
                IM_CHECK(roughnessDisabled());

                ctx->ItemClick(ctx->GetID("File's materials/Ottoman_01/Replaced/##value", node));
                IM_CHECK(replacements().size() == 1);
                IM_CHECK(replacements()[0].name == "Ottoman_01");
                IM_CHECK(replacements()[0].material == info.meshMaterials[0].material);
                IM_CHECK(!roughnessDisabled());
                ctx->ItemInputValue(ctx->GetID("File's materials/Ottoman_01/Roughness/##value", node), 0.25f);
                IM_CHECK(replacements()[0].material.roughness == static_cast<Float>(0.25));
                // the file's stays what the file describes
                IM_CHECK(session.objectInfo(index).meshMaterials[0].material == info.meshMaterials[0].material);

                ctx->ItemClick(ctx->GetID("File's materials/Ottoman_01/Replaced/##value", node));
                IM_CHECK(replacements().empty());
                IM_CHECK(roughnessDisabled());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A texture channel's one channel of its image: chosen in the channel's "Channel" row
        TEST_METHOD(choosesATextureChannelsImageChannel)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel ball;
            ball.name = "packed ball";
            ball.form.kind = FormKind::Sphere;
            ball.material.type = MaterialType::Plastic;
            auto marble = ChannelModel::image("marble");
            marble.linear = true;
            ball.material.channelOverride(MaterialChannel::Roughness) = marble;
            session.addObject(ball);
            const auto index = session.model().objects.size() - 1;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a texture channel's image channel", [&](ImGuiTestContext* ctx)
            {
                const auto imageChannel = [&]
                {
                    return session.model().objects[index].material.channelOverride(MaterialChannel::Roughness)
                        ->imageChannel;
                };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/packed ball");
                const auto node = ctx->ItemInfo("**/packed ball").ID;
                IM_CHECK(node != 0);
                IM_CHECK(imageChannel() == raytracer::ImageChannel::All);
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                ctx->ItemOpen(ctx->GetID("Material/Channels/Roughness", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Roughness/Channel/##value", node));
                ctx->ItemClick("//$FOCUSED/Green");
                IM_CHECK(imageChannel() == raytracer::ImageChannel::Green);
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemClick(ctx->GetID("Material/Channels/Roughness/Channel/##value", node));
                ctx->ItemClick("//$FOCUSED/Colour");
                IM_CHECK(imageChannel() == raytracer::ImageChannel::All);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A material's bumps (none until they have a height, their channel only then, a solid noise at first) and a
        // channel in layers: added, placed by height, slope and patches, raised and removed
        TEST_METHOD(editsBumpsAndLayersThroughTheirWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel ball;
            ball.name = "mossy ball";
            ball.form.kind = FormKind::Sphere;
            session.addObject(ball);
            const auto index = session.model().objects.size() - 1;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("bumps and layers", [&](ImGuiTestContext* ctx)
            {
                const auto material = [&]() -> const MaterialModel& { return session.model().objects[index].material; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/mossy ball");
                const auto node = ctx->ItemInfo("**/mossy ball").ID;
                IM_CHECK(node != 0);
                const auto shows = [&](const char* const row)
                {
                    return ctx->ItemInfo(ctx->GetID(row, node), ImGuiTestOpFlags_NoError).ID != 0;
                };

                // no height, no bumps: their channel only with one, a noise until it is overridden
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                IM_CHECK(!shows("Material/Channels/Bump"));
                ctx->ItemInputValue(ctx->GetID("Material/Bump height/##value", node), -0.25f);
                IM_CHECK(material().bumpHeight == static_cast<Float>(-0.25f) && material().bumpy());
                ctx->ItemOpen(ctx->GetID("Material/Channels/Bump", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Bump/Override", node));
                const auto noise = [&]() -> const SolidNoiseModel&
                {
                    return material().channelOverride(MaterialChannel::Bump)->solidNoise;
                };
                IM_CHECK(noise() == SolidNoiseModel{});
                const auto bump = [&](const std::string& name)
                {
                    return ctx->GetID(("Material/Channels/Bump/" + name).c_str(), node);
                };
                ctx->ItemInputValue(bump("Size/##value/$$1"), 2.f);
                IM_CHECK(noise().size[1] == Two<Float>());
                ctx->ItemInputValue(bump("Size/##value/$$0"), -1.f);
                IM_CHECK(noise().size[0] > Zero<Float>());
                ctx->ItemClick(bump("Shape/##value"));
                ctx->ItemClick("//$FOCUSED/Ridged");
                IM_CHECK(noise().shape == raytracer::NoiseShape::Ridged);
                ctx->ItemInputValue(bump("Octaves/##value"), 12);
                IM_CHECK(noise().octaves == SolidNoiseModel::MaxOctaves);
                ctx->ItemInputValue(bump("Detail/##value"), 3.f);
                IM_CHECK(noise().detail == One<Float>());
                // one size of features has no smaller ones
                ctx->ItemInputValue(bump("Octaves/##value"), 1);
                IM_CHECK(!shows("Material/Channels/Bump/Detail/##value"));
                const auto seed = noise().seed;
                ctx->ItemClick(bump("Seed/Another"));
                IM_CHECK(noise().seed != seed);
                // around a tree's branches
                IM_CHECK(!noise().tubeRadius);
                ctx->ItemClick(bump("Along branches/##given"));
                IM_CHECK(noise().tubeRadius.has_value());
                ctx->ItemInputValue(bump("Along branches/##value"), 0.5f);
                IM_CHECK(noise().tubeRadius == Half<Float>());
                // any other channel in its place
                ctx->ItemClick(bump("Kind/##value"));
                ctx->ItemClick("//$FOCUSED/Texture");
                IM_CHECK(material().channelOverride(MaterialChannel::Bump)->kind == ChannelKind::Texture);
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemClick(bump("Use the type's"));
                IM_CHECK(!material().channelOverride(MaterialChannel::Bump));
                ctx->ItemInputValue(ctx->GetID("Material/Bump height/##value", node), 0.f);
                IM_CHECK(!shows("Material/Channels/Bump"));

                // a wind's waves have a height of their own
                IM_CHECK(!shows("Material/Wind (m\\/s)/##value"));
                ctx->ItemClick(ctx->GetID("Material/Water waves/##value", node));
                IM_CHECK(material().wavy() && !shows("Material/Bump height/##value"));
                const auto waves = [&]() -> const WavesModel&
                {
                    return material().channelOverride(MaterialChannel::Bump)->waves;
                };
                ctx->ItemInputValue(ctx->GetID("Material/Wind (m\\/s)/##value", node), 12.f);
                IM_CHECK(waves().wind == static_cast<Float>(12));
                ctx->ItemClick(ctx->GetID("Material/Over water for/##given", node));
                IM_CHECK(waves().fetch == static_cast<Float>(1000));
                IM_CHECK(session.objectInfo(index).compiled);
                ctx->ItemInputValue(ctx->GetID("Material/Wind (m\\/s)/##value", node), -3.f);
                IM_CHECK(waves().wind == Zero<Float>() && !shows("Material/Over water for/##given"));
                ctx->ItemClick(ctx->GetID("Material/Water waves/##value", node));
                IM_CHECK(!material().channelOverride(MaterialChannel::Bump) && shows("Material/Bump height/##value"));

                const auto layers = [&]() -> const std::vector<ChannelModel>&
                {
                    return material().channelOverride(MaterialChannel::Diffusion)->layers;
                };
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                ctx->ItemOpen(ctx->GetID("Material/Channels/Diffusion", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Diffusion/Override", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Diffusion/Kind/##value", node));
                ctx->ItemClick("//$FOCUSED/Layers by place");
                IM_CHECK(layers().size() == 2);
                IM_CHECK(layers()[0].kind == ChannelKind::Constant && layers()[0].place == LayerPlaceModel{});
                IM_CHECK(layers()[1].place.steepest == static_cast<Float>(30));
                IM_CHECK(session.objectInfo(index).compiled);

                const auto upper = std::string{"Material/Channels/Diffusion/$$1/Layer 1/"};
                const auto row = [&](const std::string& name) { return ctx->GetID((upper + name).c_str(), node); };
                IM_CHECK(!shows((upper + "place/Height's blend/##value").c_str()));
                ctx->ItemClick(row("place/From the height/##given"));
                IM_CHECK(layers()[1].place.lowest == Zero<Float>());
                ctx->ItemInputValue(row("place/From the height/##value"), -2.5f);
                IM_CHECK(layers()[1].place.lowest == static_cast<Float>(-2.5f));
                ctx->ItemInputValue(row("place/Height's blend/##value"), 0.5f);
                IM_CHECK(layers()[1].place.heightBlend == Half<Float>());
                ctx->ItemInputValue(row("place/Up to the slope/##value"), 500.f);
                IM_CHECK(layers()[1].place.steepest == static_cast<Float>(180));
                IM_CHECK(!shows((upper + "place/Slope's blend/##value").c_str()));
                ctx->ItemInputValue(row("place/Cover/##value"), 0.25f);
                IM_CHECK(layers()[1].place.cover == static_cast<Float>(0.25f));
                IM_CHECK(!shows((upper + "place/Patches' softness/##value").c_str()));
                ctx->ItemInputValue(row("place/Patch size/##value"), 0.5f);
                IM_CHECK(layers()[1].place.patchSize == Half<Float>());
                ctx->ItemInputValue(row("place/Patches' softness/##value"), 9.f);
                IM_CHECK(layers()[1].place.patchSoftness == One<Float>());
                ctx->ItemClick(row("place/Seed/Another"));
                IM_CHECK(layers()[1].place.seed != LayerPlaceModel{}.seed);

                // the lowest one raised over the other: neither has a place that the lowest can't have
                ctx->ItemClick(ctx->GetID("Material/Channels/Diffusion/Add layer", node));
                IM_CHECK(layers().size() == 3);
                ctx->ItemClick(row("Raise"));
                IM_CHECK(layers()[2].place.patchSize == Half<Float>());
                ctx->ItemClick(ctx->GetID("Material/Channels/Diffusion/$$0/Below/Remove layer", node));
                IM_CHECK(layers().size() == 2 && layers()[0].place == LayerPlaceModel{});
                IM_CHECK(session.objectInfo(index).compiled);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A landscape: what it is generated from within its ranges, its clearings by their shapes and the objects they
        // lie around, which they go on naming after a rename; no anchor, as it stands by its sea
        TEST_METHOD(editsALandscapeThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel hut;
            hut.name = "hut";
            hut.form.kind = FormKind::Box;
            session.addObject(hut);
            const auto hutIndex = session.model().objects.size() - 1;
            ObjectModel hills;
            hills.name = "hills";
            hills.form = FormModel::of(FormKind::Landscape);
            hills.form.landscape.resolution = 32;
            session.addObject(hills);
            const auto index = session.model().objects.size() - 1;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a landscape", [&](ImGuiTestContext* ctx)
            {
                const auto landscape = [&]() -> const LandscapeModel&
                {
                    return session.model().objects[index].form.landscape;
                };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/hills");
                const auto node = ctx->ItemInfo("**/hills").ID;
                IM_CHECK(node != 0);
                const auto shows = [&](const char* const row)
                {
                    return ctx->ItemInfo(ctx->GetID(row, node), ImGuiTestOpFlags_NoError).ID != 0;
                };
                const auto form = [&](const std::string& row) { return ctx->GetID(("Form/" + row).c_str(), node); };

                IM_CHECK(shows("Placement/Scale/##value/$$0") && !shows("Placement/Placed by/##value"));
                const auto seed = landscape().seed;
                ctx->ItemClick(form("Seed/Another"));
                IM_CHECK(landscape().seed != seed);
                ctx->ItemInputValue(form("Size/##value/$$0"), -4.f);
                IM_CHECK(x(landscape().size) > Zero<Float>());
                ctx->ItemInputValue(form("Size/##value/$$0"), 8.f);
                ctx->ItemInputValue(form("Roughness/##value"), 7.f);
                IM_CHECK(landscape().roughness == One<Float>());
                ctx->ItemInputValue(form("Steepest (deg)/##value"), 120.f);
                IM_CHECK(landscape().steepest == static_cast<Float>(90));
                ctx->ItemInputValue(form("Erosion/##value"), 250.f);
                IM_CHECK(landscape().erosion == static_cast<Float>(250));
                ctx->ItemInputValue(form("Erosion/##value"), 0.f);
                // (a strip of one row of cells: a square of as many takes gigabytes)
                ctx->ItemInputValue(form("Size/##value/$$1"), 0.001f);
                ctx->ItemInputValue(form("Resolution/##value"), 100000);
                IM_CHECK(landscape().resolution == LandscapeModel::MaxResolution);
                ctx->ItemInputValue(form("Resolution/##value"), 32);
                ctx->ItemInputValue(form("Size/##value/$$1"), 10.f);
                // a slider that is dragged compiles it quickly, let go of in full
                ctx->ItemInputValue(form("Resolution/##value"), 300);
                const auto fullFaces = session.objectInfo(index).faces;
                ctx->MouseMove(form("Roughness/##value"));
                ctx->MouseDown();
                ctx->MouseMoveToPos(ImVec2(ctx->UiContext->IO.MousePos.x - 60.f, ctx->UiContext->IO.MousePos.y));
                IM_CHECK(landscape().roughness < One<Float>());
                IM_CHECK(session.objectInfo(index).faces * 4 < fullFaces);
                ctx->MouseUp();
                ctx->SleepShort();
                IM_CHECK(session.objectInfo(index).faces == fullFaces);
                IM_CHECK(!session.settle());
                ctx->ItemInputValue(form("Resolution/##value"), 32);
                // a level ground has no hills to shape
                ctx->ItemInputValue(form("Height/##value"), 0.f);
                IM_CHECK(!shows("Form/Erosion/##value") && !shows("Form/Ridges/##value"));
                ctx->ItemInputValue(form("Height/##value"), 2.f);
                IM_CHECK(shows("Form/Erosion/##value"));

                const auto clearing = [&]() -> const ClearingModel& { return landscape().clearings.front(); };
                ctx->ItemClick(form("Clearings/###list/Add clearing"));
                IM_CHECK(landscape().clearings.size() == 1);
                const auto list = std::string{"Clearings/###list/$$0/###clearing/"};
                const auto row = [&](const std::string& name) { return form(list + name); };
                const auto showsRow = [&](const std::string& name) { return shows(("Form/" + list + name).c_str()); };
                const auto choose = [&](const char* const shape)
                {
                    ctx->ItemClick(row("Shape/##value"));
                    ctx->ItemClick((std::string{"//$FOCUSED/"} + shape).c_str());
                };
                IM_CHECK(showsRow("Rotation (deg)/##value") && !showsRow("Radius/##value"));
                ctx->ItemClick(row("Height/##given"));
                IM_CHECK(clearing().height.has_value());
                ctx->ItemInputValue(row("Height/##value"), -0.5f);
                IM_CHECK(clearing().height == static_cast<Float>(-0.5));
                ctx->ItemClick(row("Height/##given"));
                IM_CHECK(!clearing().height);
                choose("Disc");
                IM_CHECK(!showsRow("Rotation (deg)/##value") && showsRow("Radius/##value"));
                // a rectangle's corners to begin with, never fewer than three
                choose("Outline");
                IM_CHECK(clearing().points.size() == 4);
                ctx->ItemClick(row("Corner 4/Remove"));
                IM_CHECK(clearing().points.size() == 3 && !showsRow("Corner 3/Remove"));
                ctx->ItemClick(row("Add corner"));
                IM_CHECK(clearing().points.size() == 4);
                choose("Objects");
                ctx->ItemClick(row("Add object/##value"));
                ctx->ItemClick("//$FOCUSED/hut");
                IM_CHECK(clearing().objects == std::vector<std::string>{"hut"});
                const auto info = session.objectInfo(index);
                IM_CHECK(info.compiled && info.landscape && info.landscape->clearingHeights.front());

                ctx->ItemClick("**/hut");
                const auto hutNode = ctx->ItemInfo("**/hut").ID;
                ctx->ItemInput(ctx->GetID("Name/##value", hutNode));
                ctx->KeyCharsReplaceEnter("cabin");
                IM_CHECK(session.model().objects[hutIndex].name == "cabin");
                IM_CHECK(clearing().objects == std::vector<std::string>{"cabin"});

                ctx->ItemClick(row("Remove"));
                IM_CHECK(landscape().clearings.empty());

                // a cut: a solid with its grid and a material of its walls, or the box around objects
                const auto cut = [&]() -> const LandscapeCutModel& { return landscape().cuts.front(); };
                ctx->ItemClick(form("Cuts/###list/Add cut"));
                IM_CHECK(landscape().cuts.size() == 1);
                IM_CHECK(cut().shape == CutShape::Solid && cut().solid.form.kind == FormKind::Box);
                const auto cutList = std::string{"Cuts/###list/$$0/###cut/"};
                const auto cutRow = [&](const std::string& name) { return form(cutList + name); };
                const auto showsCutRow = [&](const std::string& name)
                {
                    return shows(("Form/" + cutList + name).c_str());
                };
                IM_CHECK(session.objectInfo(index).landscape && !session.objectInfo(index).landscape->cutsMissing);
                IM_CHECK(showsCutRow("Kind/##value") && !showsCutRow("Margin/##value"));
                IM_CHECK(!showsCutRow("Spacing/##value/$$0"));
                ctx->ItemInputValue(cutRow("Count/##value/$$0"), 2);
                IM_CHECK(cut().solid.count[0] == 2 && showsCutRow("Spacing/##value/$$0"));
                ctx->ItemClick(cutRow("Own material/##value"));
                IM_CHECK(cut().solid.material.has_value());
                ctx->ItemClick(cutRow("Volume/##value"));
                ctx->ItemClick("//$FOCUSED/Around objects");
                IM_CHECK(cut().shape == CutShape::Objects);
                IM_CHECK(!showsCutRow("Kind/##value") && showsCutRow("Margin/##value"));
                IM_CHECK(showsCutRow("Own material/##value"));
                ctx->ItemInputValue(cutRow("Margin/##value"), 0.05f);
                IM_CHECK(cut().margin == static_cast<Float>(0.05f));
                ctx->ItemClick(cutRow("Add object/##value"));
                ctx->ItemClick("//$FOCUSED/cabin");
                IM_CHECK(cut().objects == std::vector<std::string>{"cabin"});
                IM_CHECK(session.objectInfo(index).compiled && !session.objectInfo(index).landscape->cutsMissing);
                ctx->ItemClick(cutRow("Remove"));
                IM_CHECK(landscape().cuts.empty());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A tree: a kind takes its shape, bark and leaves, what has no effect hides, typed values stay in their ranges,
        // its leaves have a material of their own once it is edited; on the ground where there is a landscape
        TEST_METHOD(editsATreeThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel sapling;
            sapling.name = "sapling";
            sapling.form = FormModel::of(FormKind::Tree);
            session.addObject(sapling);
            const auto index = session.model().objects.size() - 1;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a tree", [&](ImGuiTestContext* ctx)
            {
                const auto object = [&]() -> const ObjectModel& { return session.model().objects[index]; };
                const auto tree = [&]() -> const TreeModel& { return object().form.tree; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/sapling");
                const auto node = ctx->ItemInfo("**/sapling").ID;
                IM_CHECK(node != 0);
                const auto shows = [&](const char* const row)
                {
                    return ctx->ItemInfo(ctx->GetID(row, node), ImGuiTestOpFlags_NoError).ID != 0;
                };
                const auto form = [&](const std::string& row) { return ctx->GetID(("Form/" + row).c_str(), node); };

                // no landscape to stand on
                IM_CHECK(shows("Placement/Scale/##value/$$0") && !shows("Placement/Placed by/##value"));
                ctx->ItemInputValue(form("Seed/##value"), 5);
                ctx->ItemClick(form("Kind of tree/##value"));
                ctx->ItemClick("//$FOCUSED/Bush");
                const auto bush = treePreset(TreePreset::Bush);
                IM_CHECK(tree().seed == 5 && tree().stems == bush.form.tree.stems);
                IM_CHECK(object().material == bush.material && object().meshMaterials == bush.meshMaterials);
                const auto info = session.objectInfo(index);
                IM_CHECK(info.compiled && info.tree && info.tree->leaves > 0);

                IM_CHECK(shows("Form/Shorter ones/##value"));
                ctx->ItemInputValue(form("Trunks/##value"), 0);
                IM_CHECK(tree().stems == 1 && !shows("Form/Shorter ones/##value"));
                IM_CHECK(!shows("Form/Fork angle (deg)/##value"));
                ctx->ItemInputValue(form("Forks/##value"), 2);
                IM_CHECK(tree().forks == 2 && shows("Form/Fork angle (deg)/##value"));
                ctx->ItemInputValue(form("Bend/##value"), -3.f);
                IM_CHECK(tree().bend == NegativeOne<Float>());

                ctx->ItemClick(form("Branches/###list"));
                ctx->ItemClick(form("Branches/###list/$$0/###entry"));
                const auto level = std::string{"Branches/###list/$$0/###entry/"};
                IM_CHECK(shows(("Form/" + level + "Turn (deg)/##value").c_str()));
                ctx->ItemClick(form(level + "Arrangement/##value"));
                ctx->ItemClick("//$FOCUSED/To two sides");
                (ctx->Yield)(2);
                IM_CHECK(tree().branches[0].arrangement == raytracer::BranchArrangement::Flat);
                IM_CHECK(!shows(("Form/" + level + "Turn (deg)/##value").c_str()));
                ctx->ItemClick(form("Branches/###list/Add level"));
                IM_CHECK(tree().branches.size() == 2);
                ctx->ItemClick(form(level + "Remove"));
                IM_CHECK(tree().branches.size() == 1);
                ctx->ItemClick(form(level + "Remove"));
                IM_CHECK(tree().branches.empty() && !shows("Form/Crown/##value"));

                ctx->ItemClick(form("Leaves"));
                ctx->ItemInputValue(form("Leaves/Share/##value"), 2.f);
                IM_CHECK(tree().leaves.share == One<Float>());
                ctx->ItemInputValue(form("Leaves/Count/##value"), 0);
                IM_CHECK(tree().leaves.count == 0 && !shows("Form/Leaves/Shape/##value"));
                IM_CHECK(!shows("Leaves' material"));
                ctx->ItemInputValue(form("Leaves/Count/##value"), 12);
                (ctx->Yield)(2);
                ctx->ItemClick(ctx->GetID("Leaves' material", node));
                // measured leaves: a colour for what passes in place of the share, which shows again without it
                IM_CHECK(object().meshMaterials[0].material.twoSided());
                IM_CHECK(!shows("Leaves' material/Translucency/##value"));
                // a bush's leaves shine; without the sheen its roughness has nothing to set
                IM_CHECK(shows("Leaves' material/Roughness/##value"));
                ctx->ItemInputValue(ctx->GetID("Leaves' material/Sheen/##value", node), 0.f);
                IM_CHECK(object().meshMaterials[0].material.sheen == Zero<Float>());
                IM_CHECK(!shows("Leaves' material/Roughness/##value"));
                ctx->ItemInputValue(ctx->GetID("Leaves' material/Sheen/##value", node), 0.04f);
                IM_CHECK(object().meshMaterials[0].material.sheen == static_cast<Float>(0.04f));
                IM_CHECK(shows("Leaves' material/Roughness/##value"));
                ctx->ItemClick(ctx->GetID("Leaves' material/Transmitted colour/##value", node));
                IM_CHECK(!object().meshMaterials[0].material.twoSided());
                ctx->ItemInputValue(ctx->GetID("Leaves' material/Translucency/##value", node), 0.25f);
                IM_CHECK(object().meshMaterials.size() == bush.meshMaterials.size());
                IM_CHECK(object().meshMaterials[0].material.translucency == static_cast<Float>(0.25));
                ctx->ItemClick(ctx->GetID("Leaves' material/Transmitted colour/##value", node));
                IM_CHECK(object().meshMaterials[0].material.twoSided());
                IM_CHECK(!shows("Leaves' material/Translucency/##value"));

                // what it went through: a storm's rows only with a wind, how fast it rots only where something does
                ctx->ItemClick(form("Condition"));
                IM_CHECK(!shows("Form/Condition/Years to rot/##value") && !shows("Form/Condition/Anchorage/##value"));
                ctx->ItemInputValue(form("Condition/Shade/##value"), 2.f);
                IM_CHECK(tree().condition.shade == One<Float>());
                ctx->ItemInputValue(form("Condition/Shade/##value"), 0.f);
                // (without branches there is no crown to dry out)
                IM_CHECK(tree().branches.empty() && !shows("Form/Condition/Drought/##value"));
                IM_CHECK(!shows("Form/Condition/Years to moss/##value"));
                ctx->ItemInputValue(form("Condition/Years dead/##value"), 2.f);
                IM_CHECK(tree().condition.yearsDead == Two<Float>() && shows("Form/Condition/Years to rot/##value"));
                ctx->ItemInputValue(form("Condition/Years to rot/##value"), 100.f);
                IM_CHECK(tree().condition.yearsToRot == static_cast<Float>(100));
                ctx->ItemInputValue(form("Condition/Years to moss/##value"), -1.f);
                IM_CHECK(tree().condition.mossYears == Zero<Float>());
                ctx->ItemInputValue(form("Condition/Fungi per metre/##value"), -1.f);
                IM_CHECK(tree().condition.fungi == Zero<Float>());
                ctx->ItemInputValue(form("Condition/Fungi per metre/##value"), 50.f);
                IM_CHECK(tree().condition.fungi == static_cast<Float>(50));
                ctx->ItemInputValue(form("Condition/Years dead/##value"), 40.f);
                (ctx->Yield)(2);
                // (a bush's trunks are too thin for any)
                IM_CHECK(!shows("Fungi's material"));
                ctx->ItemInputValue(form("Trunk radius/##value"), 0.2f);
                (ctx->Yield)(2);
                IM_CHECK(shows("Fungi's material"));
                ctx->ItemInputValue(form("Condition/Years dead/##value"), 0.f);
                IM_CHECK(!shows("Form/Condition/Wind from (deg)/##value"));
                ctx->ItemInputValue(form("Condition/Wind (m\\/s)/##value"), 1000.f);
                ctx->ItemInputValue(form("Condition/Years ago/##value"), 3.f);
                ctx->ItemInputValue(form("Condition/Anchorage/##value"), 0.f);
                IM_CHECK(tree().condition.storm.speed == static_cast<Float>(1000));
                IM_CHECK(tree().condition.storm.yearsAgo == static_cast<Float>(3));
                (ctx->Yield)(2);
                IM_CHECK(shows("Material of the roots' earth"));
                // another kind of tree keeps it
                ctx->ItemClick(form("Kind of tree/##value"));
                ctx->ItemClick("//$FOCUSED/Birch");
                IM_CHECK(tree().condition.storm.speed == static_cast<Float>(1000));
                ctx->ItemInputValue(form("Condition/Drought/##value"), 2.f);
                IM_CHECK(tree().condition.drought == One<Float>());

                // with a landscape it may stand on the ground
                ctx->ItemClick("Add object");
                ctx->ItemClick("//$FOCUSED/Landscape");
                ctx->ItemClick("**/sapling");
                ctx->ItemClick(ctx->GetID("Placement/Placed by/##value", node));
                ctx->ItemClick("//$FOCUSED/Its foot, on the ground");
                IM_CHECK(object().placement.anchor == Anchor::Ground);
                // where its roots were the ground shows its earth, and what holds it as it falls is told
                (ctx->Yield)(2);
                const auto& objects = session.model().objects;
                const auto treeInfo = session.objectInfo(objects.size() - 2);
                const auto groundInfo = session.objectInfo(objects.size() - 1);
                IM_CHECK(treeInfo.tree && treeInfo.tree->fall == raytracer::TreeFall::Uprooted);
                IM_CHECK(!treeInfo.tree->held && groundInfo.meshMaterials.size() == 1);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // The plants on a landscape: trees that suit its size to begin with, their places, limits and variants, stones
        // in their place
        TEST_METHOD(editsALandscapesPlantsThroughTheirWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            ObjectModel hills;
            hills.name = "hills";
            hills.form = FormModel::of(FormKind::Landscape);
            hills.form.landscape.resolution = 32;
            session.addObject(hills);
            const auto index = session.model().objects.size() - 1;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("plants", [&](ImGuiTestContext* ctx)
            {
                const auto kinds = [&]() -> const std::vector<PlantsModel>&
                {
                    return session.model().objects[index].plants;
                };
                const auto count = [&]
                {
                    const auto info = session.objectInfo(index);
                    return info.landscape && !info.landscape->plants.empty() ? info.landscape->plants[0].count
                                                                             : Zero<ASizeT>();
                };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/hills");
                const auto node = ctx->ItemInfo("**/hills").ID;
                IM_CHECK(node != 0);
                ctx->ItemClick(ctx->GetID("Plants/###list/Add plants", node));
                IM_CHECK(kinds().size() == 1 && kinds()[0].plant.form.kind == FormKind::Tree);
                IM_CHECK(count() > ASizeT{50} && count() < ASizeT{1000});
                ctx->ItemClick(ctx->GetID("Plants/###list/$$0/###entry", node));
                const auto list = std::string{"Plants/###list/$$0/###entry/"};
                const auto row = [&](const std::string& name) { return ctx->GetID((list + name).c_str(), node); };
                const auto shows = [&](const std::string& name)
                {
                    return ctx->ItemInfo(row(name), ImGuiTestOpFlags_NoError).ID != 0;
                };

                const auto before = count();
                ctx->ItemInputValue(row("Density/##value"), static_cast<float>(kinds()[0].density) * 2.f);
                IM_CHECK(count() > before);
                ctx->ItemInputValue(row("Density/##value"), -1.f);
                IM_CHECK(kinds()[0].density == Zero<Float>() && count() == Zero<ASizeT>());
                ctx->ItemInputValue(row("Density/##value"), 2.f);
                // the least size takes the largest along, and the other way round
                ctx->ItemInputValue(row("Size/##value/$$0"), 0.2f);
                IM_CHECK(kinds()[0].leastSize == static_cast<Float>(0.2f)
                         && kinds()[0].mostSize >= kinds()[0].leastSize);
                ctx->ItemInputValue(row("Size/##value/$$1"), 0.05f);
                IM_CHECK(kinds()[0].mostSize == static_cast<Float>(0.05f)
                         && kinds()[0].leastSize == kinds()[0].mostSize);
                ctx->ItemInputValue(row("Variants/##value"), 0);
                IM_CHECK(kinds()[0].variants == 1);
                ctx->ItemClick(row("From height/##given"));
                IM_CHECK(kinds()[0].lowest == Zero<Float>());
                ctx->ItemInputValue(row("From height/##value"), 100.f);
                IM_CHECK(count() == Zero<ASizeT>());
                ctx->ItemClick(row("From height/##given"));
                IM_CHECK(!kinds()[0].lowest && count() > Zero<ASizeT>());
                ctx->ItemInputValue(row("Up to slope (deg)/##value"), 100.f);
                IM_CHECK(kinds()[0].steepest == static_cast<Float>(90));

                // another kind of tree with its bark and leaves, then stones
                ctx->ItemClick(row("Form/Kind of tree/##value"));
                ctx->ItemClick("//$FOCUSED/Conifer");
                const auto conifer = treePreset(TreePreset::Conifer);
                IM_CHECK(kinds()[0].plant.form == conifer.form && kinds()[0].plant.material == conifer.material);
                IM_CHECK(kinds()[0].plant.meshMaterials == conifer.meshMaterials && shows("Leaves' material"));

                // the landscape's storm and the dead ones of the kind
                const auto storm = [&]() -> const StormModel& { return session.model().objects[index].storm; };
                IM_CHECK(shows("Dead/##value") && !shows("Form/Condition/Wind (m\\/s)/##value"));
                ctx->ItemInputValue(row("Dead/##value"), 2.f);
                IM_CHECK(kinds()[0].dead == One<Float>());
                IM_CHECK(session.objectInfo(index).landscape->plants[0].dead > Zero<ASizeT>());
                ctx->ItemInputValue(row("Dead/##value"), 0.f);
                ctx->ItemInputValue(ctx->GetID("Plants/###list/Wind (m\\/s)/##value", node), 60.f);
                IM_CHECK(storm().speed == static_cast<Float>(60));
                IM_CHECK(session.objectInfo(index).landscape->plants[0].uprooted > Zero<ASizeT>());
                (ctx->Yield)(2);
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material of the pits' earth", node), ImGuiTestOpFlags_NoError).ID
                         != 0);
                ctx->ItemClick(row("Form/Condition"));
                IM_CHECK(shows("Form/Condition/Anchorage/##value") && !shows("Form/Condition/Years ago/##value"));

                ctx->ItemClick(row("Form/Kind/##value"));
                ctx->ItemClick("//$FOCUSED/Round box");
                IM_CHECK(kinds()[0].plant.form.kind == FormKind::RoundBox && !shows("Variants/##value"));
                IM_CHECK(count() > Zero<ASizeT>() && !shows("Leaves' material") && !shows("Dead/##value"));

                ctx->ItemClick(row("Remove"));
                IM_CHECK(kinds().empty());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A material's editors: a dielectric's absorption, milk glass's cloudiness, the scattering distance, tint,
        // method and anisotropy, a translucent material's translucency and its channel's override; typed values stay
        // in their ranges
        TEST_METHOD(editsAMaterialThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto& objects = session.model().objects;
            const auto found = std::ranges::find(objects, std::string{"glass teapot"}, &ObjectModel::name);
            Assert::IsTrue(found != objects.end(), L"the Cornell box's teapot", LINE_INFO());
            const auto index = static_cast<ASizeT>(found - objects.begin());
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("material editors", [&](ImGuiTestContext* ctx)
            {
                const auto material = [&]() -> const MaterialModel& { return session.model().objects[index].material; };
                ctx->SetRef("Scene (F5)");
                ctx->ItemClick("**/glass teapot");
                const auto node = ctx->ItemInfo("**/glass teapot").ID;
                IM_CHECK(node != 0);
                IM_CHECK(material().type == MaterialType::Dielectric);

                // the colour white light has after a distance; white takes nothing away: no distance row
                IM_CHECK(material().absorbs());
                ctx->ItemInputValue(ctx->GetID("Material/Absorption distance/##value", node), 2.f);
                IM_CHECK(material().absorptionDistance == Two<Float>());
                for (const auto* component : {"$$0", "$$1", "$$2"})
                {
                    ctx->ItemInputValue(
                        ctx->GetID((std::string{"Material/Absorption colour/##values/"} + component).c_str(), node), 1.f
                    );
                }
                IM_CHECK(!material().absorbs());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Absorption distance/##value", node),
                                       ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Absorption colour/##values/$$2", node), 0.5f);
                IM_CHECK(material().absorptionColor.values[2] == Half<Float>());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Absorption distance/##value", node),
                                       ImGuiTestOpFlags_NoError).ID != 0);

                // a thin film: its index and its channel only where it has a thickness
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Film's index/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Film thickness/##value", node), 5000.f);
                IM_CHECK(material().filmThickness == static_cast<Float>(5000));
                ctx->ItemInputValue(ctx->GetID("Material/Film's index/##value", node), 1.5f);
                IM_CHECK(material().filmIor == static_cast<Float>(1.5f));
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                ctx->ItemOpen(ctx->GetID("Material/Channels/Film", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Film/Override", node));
                IM_CHECK(material().channelOverride(MaterialChannel::Film).has_value());
                ctx->ItemClick(ctx->GetID("Material/Channels/Film/Use the type's", node));
                IM_CHECK(!material().channelOverride(MaterialChannel::Film));
                ctx->ItemInputValue(ctx->GetID("Material/Film thickness/##value", node), -3.f);
                IM_CHECK(material().filmThickness == Zero<Float>());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Channels/Film", node), ImGuiTestOpFlags_NoError).ID == 0);
                ctx->ItemClose(ctx->GetID("Material/Channels", node));

                // clear glass has no scattering rows
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Scattering method/##value", node), ImGuiTestOpFlags_NoError)
                         .ID == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Cloudiness/##value", node), 0.5f);
                IM_CHECK(material().cloudiness == Half<Float>());
                IM_CHECK(material().scatters());
                ctx->ItemInputValue(ctx->GetID("Material/Cloudiness/##value", node), 3.f);
                IM_CHECK(material().cloudiness == One<Float>());
                ctx->ItemClick(ctx->GetID("Material/Scattering method/##value", node));
                ctx->ItemClick("//$FOCUSED/Random walk");
                IM_CHECK(material().subsurfaceMethod == ScatteringMethod::RandomWalk);
                ctx->ItemInputValue(ctx->GetID("Material/Anisotropy/##value", node), -2.f);
                IM_CHECK(material().anisotropy == -MaterialModel::MaxAnisotropy);
                ctx->ItemInputValue(ctx->GetID("Material/Scattering distance/##value", node), 0.25f);
                IM_CHECK(material().scatteringDistance == static_cast<Float>(0.25f));
                ctx->ItemInputValue(ctx->GetID("Material/Scattering tint/##values/$$1", node), 0.5f);
                IM_CHECK(material().scatteringTint.values[1] == Half<Float>());
                // nothing to tint without a distance: no tint rows
                ctx->ItemInputValue(ctx->GetID("Material/Scattering distance/##value", node), 0.f);
                IM_CHECK(material().scatteringDistance == Zero<Float>());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Scattering tint/##space", node), ImGuiTestOpFlags_NoError)
                         .ID == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Scattering distance/##value", node), 0.25f);
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Scattering tint/##space", node), ImGuiTestOpFlags_NoError)
                         .ID != 0);

                ctx->ItemClick(ctx->GetID("Material/Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Subsurface");
                IM_CHECK(material().type == MaterialType::Subsurface);
                ctx->ItemClick(ctx->GetID("Material/Scattering method/##value", node));
                ctx->ItemClick("//$FOCUSED/Profile");
                IM_CHECK(material().subsurfaceMethod == ScatteringMethod::Profile);
                // the profile has no phase function: no anisotropy row
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Anisotropy/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                // the whole range of a reflectance; without a specular lobe no roughness row
                ctx->ItemInputValue(ctx->GetID("Material/Specular (F0)/##value", node), 0.75f);
                IM_CHECK(material().specular == static_cast<Float>(0.75f));
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Roughness/##value", node), ImGuiTestOpFlags_NoError).ID
                         != 0);
                ctx->ItemInputValue(ctx->GetID("Material/Specular (F0)/##value", node), 0.f);
                IM_CHECK(material().specular == Zero<Float>());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Roughness/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);

                // a plastic's metalness, whose lobe has a roughness without a coat too; its channel in its place
                ctx->ItemClick(ctx->GetID("Material/Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Plastic");
                IM_CHECK(material().type == MaterialType::Plastic);
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Roughness/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Metalness/##value", node), 0.25f);
                IM_CHECK(material().metalness == static_cast<Float>(0.25f));
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Roughness/##value", node), ImGuiTestOpFlags_NoError).ID
                         != 0);
                ctx->ItemInputValue(ctx->GetID("Material/Metalness/##value", node), 7.f);
                IM_CHECK(material().metalness == One<Float>());
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                ctx->ItemOpen(ctx->GetID("Material/Channels/Metalness", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Metalness/Override", node));
                IM_CHECK(material().channelOverride(MaterialChannel::Metalness).has_value());
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Metalness/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                ctx->ItemClick(ctx->GetID("Material/Channels/Metalness/Use the type's", node));
                IM_CHECK(!material().channelOverride(MaterialChannel::Metalness));
                ctx->ItemClose(ctx->GetID("Material/Channels", node));

                ctx->ItemClick(ctx->GetID("Material/Type/##value", node));
                ctx->ItemClick("//$FOCUSED/Translucent");
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Metalness/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                IM_CHECK(material().type == MaterialType::Translucent);
                IM_CHECK(ctx->ItemInfo(ctx->GetID("Material/Anisotropy/##value", node), ImGuiTestOpFlags_NoError).ID
                         == 0);
                ctx->ItemInputValue(ctx->GetID("Material/Translucency/##value", node), 0.25f);
                IM_CHECK(material().translucency == static_cast<Float>(0.25f));
                ctx->ItemInputValue(ctx->GetID("Material/Translucency/##value", node), -1.f);
                IM_CHECK(material().translucency == Zero<Float>());

                // the translucency channel's override starts from the type's
                ctx->ItemInputValue(ctx->GetID("Material/Translucency/##value", node), 0.75f);
                ctx->ItemOpen(ctx->GetID("Material/Channels", node));
                ctx->ItemOpen(ctx->GetID("Material/Channels/Translucency", node));
                ctx->ItemClick(ctx->GetID("Material/Channels/Translucency/Override", node));
                const auto& overridden = material().channelOverride(MaterialChannel::Translucency);
                IM_CHECK(overridden.has_value());
                IM_CHECK(*overridden == material().typeChannel(MaterialChannel::Translucency));
                ctx->ItemClick(ctx->GetID("Material/Channels/Translucency/Use the type's", node));
                IM_CHECK(!material().channelOverride(MaterialChannel::Translucency));
                IM_CHECK(session.objectInfo(index).compiled);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A sky's portals: added at the camera's look-at point, named, turned and sized (a size stays above 0),
        // compiled into the scene's, removed; a colour background shows none
        TEST_METHOD(editsABackgroundsPortalsThroughItsWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            const auto outdoors = findScene("outdoors");
            Assert::IsTrue(outdoors.has_value(), L"the Outdoors scene", LINE_INFO());
            session.open(sceneCatalog()[*outdoors], static_cast<int>(*outdoors), true);
            Assert::IsTrue(session.model().background.kind == BackgroundKind::Sky, L"a sky", LINE_INFO());
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a background's portals", [&](ImGuiTestContext* ctx)
            {
                const auto portals = [&]() -> const std::vector<PortalModel>&
                {
                    return session.model().background.portals;
                };
                ctx->SetRef("Scene (F5)");
                const auto background = ctx->ItemInfo("**/Background").ID;
                IM_CHECK(background != 0);
                IM_CHECK(portals().empty());
                ctx->ItemOpen(ctx->GetID("Portals/###list", background));
                ctx->ItemClick(ctx->GetID("Portals/###list/Add portal", background));
                IM_CHECK(portals().size() == 1);
                IM_CHECK(allTrue(portals()[0].position == session.model().camera.lookAt));
                IM_CHECK(allTrue(portals()[0].size == One<Float2>()));
                IM_CHECK(counted.scene.getEnvironmentPortals().size() == 1);

                const auto portal = [&](const char* path)
                {
                    return ctx->GetID((std::string{"Portals/###list/$$0/###portal/"} + path).c_str(), background);
                };
                ctx->ItemInputValue(portal("Name/##value"), "window");
                IM_CHECK(portals()[0].name == "window");
                ctx->ItemInputValue(portal("Position/##value/$$0"), -4.f);
                IM_CHECK(x(portals()[0].position) == static_cast<Float>(-4));
                ctx->ItemInputValue(portal("Rotation/##value/$$1"), 90.f);
                IM_CHECK(y(portals()[0].rotation) == static_cast<Float>(90));
                ctx->ItemInputValue(portal("Size/##value/$$0"), 2.5f);
                IM_CHECK(x(portals()[0].size) == static_cast<Float>(2.5));
                ctx->ItemInputValue(portal("Size/##value/$$1"), -1.f);
                IM_CHECK(y(portals()[0].size) > Zero<Float>());
                // turned about y, it faces +x
                IM_CHECK(counted.scene.getEnvironmentPortals().normalX[0] > static_cast<Float>(0.999));

                ctx->ItemClick(ctx->GetID("Portals/###list/Add portal", background));
                IM_CHECK(portals().size() == 2);
                ctx->ItemClick(portal("Remove"));
                IM_CHECK(portals().size() == 1);
                IM_CHECK(portals()[0].name.empty());
                IM_CHECK(counted.scene.getEnvironmentPortals().size() == 1);

                // a colour has none: the rows go, the scene's portals too
                ctx->ItemClick(ctx->GetID("Kind/##value", background));
                ctx->ItemClick("//$FOCUSED/Colour");
                IM_CHECK(session.model().background.kind == BackgroundKind::Color);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Portals/###list", background)));
                IM_CHECK(counted.scene.getEnvironmentPortals().empty());
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());
        }

        // A sky's stars and its air: the rows that have an effect alone show, and another seed gives others
        TEST_METHOD(editsASkysStarsAndItsAir)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            session.edit().background.kind = BackgroundKind::Sky;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a sky's stars", [&](ImGuiTestContext* ctx)
            {
                const auto& sky = session.model().background;
                ctx->SetRef("Scene (F5)");
                const auto background = ctx->ItemInfo("**/Background").ID;
                IM_CHECK(background != 0);
                const auto shows = [&](const char* const label)
                {
                    // (the engine keeps an item's info for two frames after it was drawn last)
                    (ctx->Yield)(3);
                    return ctx->ItemExists(ctx->GetID((std::string{label} + "/##value").c_str(), background));
                };
                IM_CHECK(shows("Turbidity") && !shows("Environment light") && !shows("Star seed"));

                ctx->ItemClick(ctx->GetID("Stars/##value", background));
                IM_CHECK(sky.stars == StarsModel{});
                const auto starLight = session.starLight();
                IM_CHECK(starLight > Zero<Float>());
                ctx->ItemInputValue(ctx->GetID("Star brightness/##value", background), 1000.f);
                IM_CHECK(session.starLight() > static_cast<Float>(999) * starLight);
                const auto seed = sky.stars->seed;
                ctx->ItemClick(ctx->GetID("Star seed/Another", background));
                IM_CHECK(sky.stars->seed != seed && sky.stars->seed >= 0 && sky.stars->seed <= StarsModel::MaxSeed);
                ctx->ItemInputValue(ctx->GetID("Star seed/##value", background), 12);
                IM_CHECK(sky.stars->seed == 12);
                ctx->ItemInputValue(ctx->GetID("Airglow/##value", background), 3.f);
                IM_CHECK(sky.airglow == static_cast<Float>(3));

                // the band's place without a band
                IM_CHECK(shows("Galaxy tilt"));
                ctx->ItemInputValue(ctx->GetID("Galaxy tilt/##value", background), 90.f);
                IM_CHECK(sky.stars->galaxyTilt == static_cast<Float>(90));
                ctx->ItemInputValue(ctx->GetID("Galaxy/##value", background), 0.f);
                IM_CHECK(!shows("Galaxy tilt") && !shows("Galaxy node") && !shows("Galaxy middle"));

                // space: none of what the air makes, portals where it is a light
                ctx->ItemClick(ctx->GetID("Air/##value", background));
                IM_CHECK(!sky.air && counted.scene.environment() == nullptr);
                IM_CHECK(!shows("Turbidity") && !shows("Airglow") && shows("Latitude") && shows("Brightness"));
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Portals/###list", background)));
                ctx->ItemClick(ctx->GetID("Environment light/##value", background));
                IM_CHECK(sky.environmentLight && counted.scene.environment() != nullptr);
                (ctx->Yield)(3);
                IM_CHECK(ctx->ItemExists(ctx->GetID("Portals/###list", background)));
                ctx->ItemClick(ctx->GetID("Stars/##value", background));
                // (the sun shines without them)
                IM_CHECK(!sky.stars && shows("Brightness") && shows("Latitude") && !shows("Environment light"));
                ctx->ItemOpen(ctx->GetID("Sun", background));
                ctx->ItemInputValue(ctx->GetID("Sun/Brightness/##value", background), 0.f);
                IM_CHECK(!shows("Brightness") && !shows("Latitude"));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A sky's suns, moons and planets: added, changed and removed, each a light of the scene, the rows that have an
        // effect alone
        TEST_METHOD(editsASkysSunsMoonsAndPlanets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            session.edit().background.kind = BackgroundKind::Sky;
            const auto lampCount = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a sky's suns and moons", [&](ImGuiTestContext* ctx)
            {
                const auto& sky = session.model().background;
                ctx->SetRef("Scene (F5)");
                const auto background = ctx->ItemInfo("**/Background").ID;
                IM_CHECK(background != 0);
                const auto shows = [&](const std::string& path)
                {
                    (ctx->Yield)(3);
                    return ctx->ItemExists(ctx->GetID((path + "/##value").c_str(), background));
                };
                const auto open = [&](const char* const path) { ctx->ItemOpen(ctx->GetID(path, background)); };
                const auto click = [&](const char* const path) { ctx->ItemClick(ctx->GetID(path, background)); };

                open("Sun");
                ctx->ItemInputValue(ctx->GetID("Sun/Temperature/##value", background), 4000.f);
                IM_CHECK(sky.sun.temperature == static_cast<Float>(4000));
                ctx->ItemInputValue(ctx->GetID("Sun/Brightness/##value", background), 0.f);
                IM_CHECK(!shows("Sun/Temperature") && !shows("Sun/Distance"));
                ctx->ItemInputValue(ctx->GetID("Sun/Brightness/##value", background), 1.f);
                IM_CHECK(counted.scene.getLights().size() == lampCount + 1);
                ctx->ItemClose(ctx->GetID("Sun", background));

                open("Suns/###list");
                click("Suns/###list/Add sun");
                IM_CHECK(sky.suns.size() == 1 && counted.scene.getLights().size() == lampCount + 2);
                open("Suns/###list/$$0/###entry");
                ctx->ItemInputValue(
                    ctx->GetID("Suns/###list/$$0/###entry/Inclination/##value", background), 30.f
                );
                IM_CHECK(sky.suns[0].orbit.inclination == static_cast<Float>(30));
                IM_CHECK(!shows("Suns/###list/$$0/###entry/Nearest at"));
                ctx->ItemInputValue(
                    ctx->GetID("Suns/###list/$$0/###entry/Eccentricity/##value", background), 0.25f
                );
                IM_CHECK(sky.suns[0].orbit.eccentricity == static_cast<Float>(0.25));
                IM_CHECK(shows("Suns/###list/$$0/###entry/Nearest at"));
                click("Suns/###list/$$0/###entry/Remove");
                IM_CHECK(sky.suns.empty() && counted.scene.getLights().size() == lampCount + 1);
                ctx->ItemClose(ctx->GetID("Suns/###list", background));

                open("Bodies/###list");
                click("Bodies/###list/Add moon");
                click("Bodies/###list/Add planet");
                IM_CHECK(sky.bodies.size() == 2 && counted.scene.getLights().size() == lampCount + 3);
                IM_CHECK(sky.bodies[0] == CelestialBodyModel{} && sky.bodies[1].rings.has_value());
                const std::string moon = "Bodies/###list/$$0/###entry";
                open(moon.c_str());
                IM_CHECK(shows(moon + "/Craters") && !shows(moon + "/Bands") && !shows(moon + "/Rings to"));
                ctx->ItemInputValue(ctx->GetID((moon + "/Radius/##value").c_str(), background), 5000.f);
                IM_CHECK(sky.bodies[0].radius == static_cast<Float>(5000));
                click((moon + "/Rings/##value").c_str());
                IM_CHECK(sky.bodies[0].rings == RingsModel{} && shows(moon + "/Rings to"));
                click((moon + "/Surface/##value").c_str());
                ctx->ItemClick("//$FOCUSED/Gas");
                IM_CHECK(sky.bodies[0].surface == raytracer::sky::SurfaceKind::Gas);
                IM_CHECK(!shows(moon + "/Craters") && shows(moon + "/Turbulence"));
                click((moon + "/Remove").c_str());
                IM_CHECK(sky.bodies.size() == 1 && counted.scene.getLights().size() == lampCount + 2);
                ctx->ItemClose(ctx->GetID("Bodies/###list", background));

                open("Clouds/###list");
                IM_CHECK(!shows("Clouds/###list/Sunlight"));
                click("Clouds/###list/Add cumulus");
                click("Clouds/###list/Add cirrus");
                IM_CHECK(sky.clouds.size() == 2 && session.throughClouds() < One<Float>());
                const std::string layer = "Clouds/###list/$$0/###entry";
                open(layer.c_str());
                ctx->ItemInputValue(ctx->GetID((layer + "/Base height/##value").c_str(), background), 900.f);
                IM_CHECK(sky.clouds[0].height == static_cast<Float>(900));
                ctx->ItemInputValue(ctx->GetID((layer + "/Rain/##value").c_str(), background), 5.f);
                IM_CHECK(sky.clouds[0].rain == static_cast<Float>(5));
                click((layer + "/Kind/##value").c_str());
                ctx->ItemClick("//$FOCUSED/Altocumulus");
                IM_CHECK(sky.clouds[0].height == CloudsModel::of(sky.clouds[0].kind).height);
                ctx->ItemInputValue(ctx->GetID((layer + "/Cover/##value").c_str(), background), 0.f);
                IM_CHECK(!shows(layer + "/Base height"));
                click((layer + "/Remove").c_str());
                IM_CHECK(sky.clouds.size() == 1);
                click("Air/##value");
                IM_CHECK(!shows("Clouds/###list"));
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A colour background as an environment light with its portals, a sun beside it whose disc shows, an ambient
        // light that follows the background: the rows that have an effect alone show
        TEST_METHOD(editsAColourBackgroundsLightAndItsSun)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            Assert::IsTrue(session.model().background.kind == BackgroundKind::Color, L"a colour", LINE_INFO());
            const auto index = session.model().lights.size();
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a colour background's light", [&](ImGuiTestContext* ctx)
            {
                const auto& model = session.model();
                ctx->SetRef("Scene (F5)");
                const auto background = ctx->ItemInfo("**/Background").ID;
                const auto ambient = ctx->ItemInfo("**/Ambient light").ID;
                IM_CHECK(background != 0 && ambient != 0);

                ctx->ItemInputValue(ctx->GetID("Brightness/##value", background), 2.f);
                ctx->ItemClick(ctx->GetID("Colour/##space", background));
                ctx->ItemClick("//$FOCUSED/$$5/Blackbody");
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Portals/###list", background)));
                ctx->ItemClick(ctx->GetID("Environment light/##value", background));
                IM_CHECK(model.background.environmentLight);
                IM_CHECK(counted.scene.environment() != nullptr);
                IM_CHECK(session.environmentLight() > static_cast<Float>(1.9));
                IM_CHECK(ctx->ItemExists(ctx->GetID("Portals/###list", background)));

                // the ambient light: its own colour, then the background's times a share
                IM_CHECK(ctx->ItemExists(ctx->GetID("Brightness/##value", ambient)));
                ctx->ItemClick(ctx->GetID("From background/##value", ambient));
                IM_CHECK(model.ambient.backgroundShare == One<Float>());
                // (the engine keeps an item's info for two frames after it was drawn last)
                (ctx->Yield)(3);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Brightness/##value", ambient)));
                ctx->ItemInputValue(ctx->GetID("Share/##value", ambient), 0.25f);
                IM_CHECK(model.ambient.backgroundShare == static_cast<Float>(0.25));
                IM_CHECK(std::abs(session.ambientLight() - Half<Float>()) < static_cast<Float>(0.01));
                ctx->ItemInputValue(ctx->GetID("Brightness/##value", background), 4.f);
                IM_CHECK(std::abs(session.ambientLight() - One<Float>()) < static_cast<Float>(0.02));
                ctx->ItemClick(ctx->GetID("From background/##value", ambient));
                IM_CHECK(!model.ambient.backgroundShare);
                IM_CHECK(session.ambientLight() == Zero<Float>());

                // a sun: its disc needs an angular radius
                ctx->ItemClick("Add light");
                ctx->ItemClick("//$FOCUSED/Directional");
                IM_CHECK(model.lights.size() == index + 1);
                const auto node = ctx->ItemInfo("**/directional light").ID;
                IM_CHECK(node != 0);
                ctx->ItemInputValue(ctx->GetID("Angular radius/##value", node), 0.f);
                (ctx->Yield)(3);
                IM_CHECK(!ctx->ItemExists(ctx->GetID("Shows its disc/##value", node)));
                ctx->ItemInputValue(ctx->GetID("Angular radius/##value", node), 2.f);
                ctx->ItemClick(ctx->GetID("Shows its disc/##value", node));
                IM_CHECK(model.lights[index].showsDisc);
                IM_CHECK(counted.scene.getLights()[index]->showsDisc);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
        }

        // A scene's fogs: added, named and edited, compiled into the scene's, removed; the rows without effect (the
        // place of a fog that is everywhere, the base height without a falloff, the wisps' size without wisps) hidden
        TEST_METHOD(editsAScenesFogsThroughTheirWidgets)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            Assert::IsTrue(session.model().fogs.empty(), L"no fog", LINE_INFO());
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("a scene's fogs", [&](ImGuiTestContext* ctx)
            {
                const auto fogs = [&]() -> const std::vector<FogModel>&
                {
                    return session.model().fogs;
                };
                ctx->SetRef("Scene (F5)");
                const auto list = ctx->ItemInfo("**/###fogs").ID;
                IM_CHECK(list != 0);
                ctx->ItemOpen(list);
                ctx->ItemClick(ctx->GetID("Add fog", list));
                IM_CHECK(fogs().size() == 1);
                IM_CHECK(fogs()[0] == FogModel{});
                IM_CHECK(counted.scene.getFog() != nullptr);

                const auto fog = [&](const char* path)
                {
                    return ctx->GetID((std::string{"$$0/###fog/"} + path).c_str(), list);
                };
                ctx->ItemInputValue(fog("Name/##value"), "mist");
                IM_CHECK(fogs()[0].name == "mist");
                ctx->ItemInputValue(fog("Distance/##value"), 4.f);
                IM_CHECK(fogs()[0].distance == static_cast<Float>(4));
                IM_CHECK(counted.scene.getFog()->volume(0).distance == static_cast<Float>(4));
                ctx->ItemInputValue(fog("Distance/##value"), -1.f);
                IM_CHECK(fogs()[0].distance > Zero<Float>());
                ctx->ItemInputValue(fog("Anisotropy/##value"), 0.5f);
                IM_CHECK(fogs()[0].anisotropy == Half<Float>());

                IM_CHECK(!ctx->ItemExists(fog("Position/##value/$$0")));
                ctx->ItemClick(fog("Shape/##value"));
                ctx->ItemClick("//$FOCUSED/Ellipsoid");
                IM_CHECK(fogs()[0].shape == raytracer::FogShape::Ellipsoid);
                ctx->ItemInputValue(fog("Position/##value/$$1"), 2.f);
                IM_CHECK(y(fogs()[0].position) == Two<Float>());
                ctx->ItemInputValue(fog("Size/##value/$$0"), -1.f);
                IM_CHECK(x(fogs()[0].size) > Zero<Float>());
                ctx->ItemInputValue(fog("Softness/##value"), 0.25f);
                IM_CHECK(fogs()[0].softness == static_cast<Float>(0.25));

                // a form in place of the ellipsoid: its scale and its rows, without the size
                IM_CHECK(!ctx->ItemExists(fog("Scale/##value/$$0")));
                ctx->ItemClick(fog("Shape/##value"));
                ctx->ItemClick("//$FOCUSED/Form");
                IM_CHECK(fogs()[0].shape == raytracer::FogShape::Form);
                IM_CHECK(counted.scene.getFog()->hasForm(0));
                IM_CHECK(!ctx->ItemExists(fog("Size/##value/$$0")));
                IM_CHECK(counted.scene.getFog()->volume(0).isSoftEdged());
                ctx->ItemInputValue(fog("Softness/##value"), 0.5f);
                IM_CHECK(fogs()[0].softness == Half<Float>());
                ctx->ItemInputValue(fog("Scale/##value/$$0"), 3.f);
                IM_CHECK(x(fogs()[0].scale) == static_cast<Float>(3));
                IM_CHECK(ctx->ItemExists(fog("Form/Operation/##value")));
                ctx->ItemClick(fog("Form/Kind/##value"));
                IM_CHECK(!ctx->ItemExists("//$FOCUSED/Disc"));
                ctx->ItemClick("//$FOCUSED/Torus");
                IM_CHECK(fogs()[0].form.kind == FormKind::Torus);
                IM_CHECK(counted.scene.getFog()->count() == 1);

                IM_CHECK(!ctx->ItemExists(fog("Base height/##value")));
                ctx->ItemInputValue(fog("Falloff height/##value"), 0.5f);
                ctx->ItemInputValue(fog("Base height/##value"), -1.f);
                IM_CHECK(fogs()[0].baseHeight == NegativeOne<Float>());
                IM_CHECK(!ctx->ItemExists(fog("Wisp size/##value")));
                ctx->ItemInputValue(fog("Wisps/##value"), 0.5f);
                ctx->ItemInputValue(fog("Wisp size/##value"), 0.25f);
                IM_CHECK(fogs()[0].wispSize == static_cast<Float>(0.25));
                IM_CHECK(counted.scene.getFog()->volume(0).wisps == Half<Float>());

                ctx->ItemClick(ctx->GetID("Add fog", list));
                IM_CHECK(fogs().size() == 2);
                // a click on a fog's label selects it; the selection stays with it as the one before goes
                ctx->ItemClick(ctx->GetID("$$1/###fog", list));
                IM_CHECK((session.selection == SceneSelection{SelectionKind::Fog, 1}));
                ctx->ItemClick(fog("Remove"));
                IM_CHECK((session.selection == SceneSelection{SelectionKind::Fog, 0}));
                IM_CHECK(fogs().size() == 1);
                IM_CHECK(fogs()[0].name.empty());
                IM_CHECK(counted.scene.getFog()->count() == 1);
                ctx->ItemClick(fog("Remove"));
                IM_CHECK(session.selection == SceneSelection{});
                IM_CHECK(fogs().empty());
                IM_CHECK(counted.scene.getFog() == nullptr);
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());
        }

        // Notes typed into the panel (the scene's, a light's) edit the model and mark it edited, but the image doesn't
        // show them: nothing is handed over to render
        TEST_METHOD(typesNotesWithoutRendering)
        {
            enterDataDirectory();
            ImGuiFrames frames;
            SceneExplorer explorer{nullptr};
            CountedSession counted;
            auto& session = counted.session;
            session.open(sceneCatalog()[0], 0, true);
            const auto description = session.model().description;
            PanelDriver driver{explorer, session};

            const auto failure = driver.run("notes", [&](ImGuiTestContext* ctx)
            {
                ctx->SetRef("Scene (F5)");
                // the scene's notes, the first row
                ctx->ItemClick("**/Notes/##value");
                ctx->KeyPress(ImGuiMod_Ctrl | ImGuiKey_End);
                ctx->KeyChars(" Edited.");
                ctx->MouseClickOnVoid();
                IM_CHECK(session.model().description == description + " Edited.");

                ctx->ItemClick("**/ceiling light");
                const auto node = ctx->ItemInfo("**/ceiling light").ID;
                IM_CHECK(node != 0);
                ctx->ItemClick(ctx->GetID("Notes/##value", node));
                ctx->KeyCharsReplace("Tuned by hand");
                ctx->MouseClickOnVoid();
                IM_CHECK(session.model().lights[0].description == "Tuned by hand");
            });
            Assert::IsTrue(failure.empty(), failure.c_str(), LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, counted.handOvers, L"nothing handed over", LINE_INFO());
            Assert::IsFalse(driver.changes.scene, L"no render", LINE_INFO());
        }
    };
}
