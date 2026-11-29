#include "raytracerui_tests.h"

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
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
                std::make_unique<raytracer::BruteForceSAHKDTreeBalancer>()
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
            SceneExplorer::View view{compileCamera(CameraModel{}), 45.f};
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

            for (const auto type : {LightType::Point, LightType::Sphere, LightType::Box, LightType::Directional})
            {
                LightModel light;
                light.type = type;
                session.addLight(light);
                frames.draw(explorer, session);
            }
            for (const auto kind : {FormKind::Sphere, FormKind::Box, FormKind::Plane, FormKind::Mesh})
            {
                ObjectModel object;
                object.form.kind = kind;
                object.form.mesh = kind == FormKind::Mesh ? "teapot" : "";
                object.material.type = MaterialType::Dielectric;
                object.material.channelOverride(MaterialChannel::Roughness) = ChannelModel::product({
                    ChannelModel::noiseOf(NoiseKind::Simplex, 3), ChannelModel::image("marble"),
                    ChannelModel::constant(Color::grey(0.5f))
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
    };
}
