#include "raytracerui_tests.h"

#include <scene_combo.h>

#include <imgui.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>

namespace raytracerui::test
{
    namespace
    {
        // The dropdown in a window of an ImGui context without a renderer, driven by Dear ImGui Test Engine: the test
        // opens the list and picks from it as a user does
        class ComboDriver
        {
        public:
            using Test = std::function<void(ImGuiTestContext*)>;

            // The shown scene, and how often another one was picked
            int index;
            int picks{};

            explicit ComboDriver(const int shown) : index(shown)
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
                engine = ImGuiTestEngine_CreateContext();
                auto& engineIO = ImGuiTestEngine_GetIO(engine);
                engineIO.ConfigRunSpeed = ImGuiTestRunSpeed_Fast;
                engineIO.ConfigNoThrottle = true;
                engineIO.ConfigSavedSettings = false;
                engineIO.ConfigCaptureEnabled = false;
                engineIO.ConfigMouseDrawCursor = false;
                ImGuiTestEngine_Start(engine, ImGui::GetCurrentContext());
            }

            ~ComboDriver()
            {
                ImGuiTestEngine_Stop(engine);
                ImGui::DestroyContext();
                ImGuiTestEngine_DestroyContext(engine);
            }

            ComboDriver(const ComboDriver&) = delete;
            ComboDriver& operator=(const ComboDriver&) = delete;

            // Whether the test passed
            [[nodiscard]] bool run(Test test)
            {
                current = std::move(test);
                auto* registered = IM_REGISTER_TEST(engine, "combo", "scenes");
                registered->UserData = this;
                registered->GuiFunc = [](ImGuiTestContext* ctx)
                {
                    auto& driver = *static_cast<ComboDriver*>(ctx->Test->UserData);
                    ImGui::SetNextWindowPos(ImVec2(10.f, 10.f));
                    ImGui::SetNextWindowSize(ImVec2(400.f, 100.f));
                    if (ImGui::Begin("Config"))
                    {
                        driver.picks += sceneCombo("Scene", driver.index) ? 1 : 0;
                    }
                    ImGui::End();
                };
                registered->TestFunc = [](ImGuiTestContext* ctx)
                {
                    ctx->SetRef("Config");
                    static_cast<ComboDriver*>(ctx->Test->UserData)->current(ctx);
                };
                ImGuiTestEngine_QueueTest(engine, registered);
                constexpr auto MaxFrames = 10000;
                for (auto frame = 0; frame < MaxFrames && !ImGuiTestEngine_IsTestQueueEmpty(engine); ++frame)
                {
                    ImGui::GetIO().DeltaTime = 1.f / 60.f;
                    ImGui::NewFrame();
                    ImGui::Render();
                    ImGuiTestEngine_PostSwap(engine);
                }
                return registered->Output.Status == ImGuiTestStatus_Success;
            }

        private:
            ImGuiTestEngine* engine{};
            Test current;
        };

        [[nodiscard]] int indexOf(const std::string_view id)
        {
            const auto found = findScene(id);
            Assert::IsTrue(found.has_value(), L"in the catalog", LINE_INFO());
            return static_cast<int>(*found);
        }
    }

    TEST_CLASS (SceneComboTest)
    {
        public
        :
        // A scene of a later group: its index is the catalog's, the headings above it don't count. Picking the shown
        // scene again picks none
        TEST_METHOD(picksAScenePastTheHeadings)
        {
            ComboDriver driver{0};
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemClick("Scene");
                ctx->ItemClick("//$FOCUSED/Spot Optics");
                IM_CHECK(driver.index == indexOf("spot-optics"));
                IM_CHECK(driver.picks == 1);
                ctx->ItemClick("Scene");
                ctx->ItemClick("//$FOCUSED/Spot Optics");
                IM_CHECK(driver.picks == 1);
            });
            Assert::IsTrue(passed, L"picked", LINE_INFO());
        }

        // The whole list is seen at once: every scene lies in the opened list's window without scrolling
        TEST_METHOD(showsAllScenesAtOnce)
        {
            ComboDriver driver{0};
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemClick("Scene");
                const auto* list = ctx->GetWindowByRef("//$FOCUSED");
                IM_CHECK(list != nullptr);
                IM_CHECK(list->ScrollMax.y == 0.f);
                for (const auto& entry : sceneCatalog())
                {
                    IM_CHECK(ctx->ItemExists((std::string{"//$FOCUSED/"} + entry.label).c_str()));
                }
            });
            Assert::IsTrue(passed, L"all scenes shown", LINE_INFO());
        }

        // A scene file opened in the explorer has no entry: none is shown, any can be picked
        TEST_METHOD(picksFromAListThatShowsNone)
        {
            ComboDriver driver{-1};
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemClick("Scene");
                ctx->ItemClick("//$FOCUSED/Cornell Box");
                IM_CHECK(driver.index == 0);
                IM_CHECK(driver.picks == 1);
            });
            Assert::IsTrue(passed, L"picked", LINE_INFO());
        }
    };
}
