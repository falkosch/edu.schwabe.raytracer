#include "raytracerui_tests.h"

#include <DiscardPrompt.h>

#include <imgui.h>

#include <functional>
#include <string>
#include <utility>

namespace raytracerui::test
{
    namespace
    {
        // The prompt in a window of an ImGui context without a renderer, driven by Dear ImGui Test Engine: a button
        // requests the action as for an edited scene, the test answers the question as a user does
        class PromptDriver
        {
        public:
            using Test = std::function<void(ImGuiTestContext*)>;

            DiscardPrompt prompt;
            // How often the action ran, and how often draw() told of its change
            int runs{};
            int changes{};

            PromptDriver()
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

            ~PromptDriver()
            {
                ImGuiTestEngine_Stop(engine);
                ImGui::DestroyContext();
                ImGuiTestEngine_DestroyContext(engine);
            }

            PromptDriver(const PromptDriver&) = delete;
            PromptDriver& operator=(const PromptDriver&) = delete;

            // Whether the test passed
            [[nodiscard]] bool run(Test test)
            {
                current = std::move(test);
                auto* registered = IM_REGISTER_TEST(engine, "prompt", "discard");
                registered->UserData = this;
                registered->GuiFunc = [](ImGuiTestContext* ctx)
                {
                    auto& driver = *static_cast<PromptDriver*>(ctx->Test->UserData);
                    ImGui::SetNextWindowPos(ImVec2(10.f, 10.f));
                    ImGui::SetNextWindowSize(ImVec2(400.f, 100.f));
                    if (ImGui::Begin("Scene"))
                    {
                        if (ImGui::Button("Open"))
                        {
                            driver.prompt.request(true, [&driver]
                            {
                                ++driver.runs;
                                return true;
                            });
                        }
                        driver.changes += driver.prompt.draw() ? 1 : 0;
                    }
                    ImGui::End();
                };
                registered->TestFunc = [](ImGuiTestContext* ctx)
                {
                    ctx->SetRef("Scene");
                    static_cast<PromptDriver*>(ctx->Test->UserData)->current(ctx);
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

        [[nodiscard]] std::string inPrompt(const char* const button)
        {
            return std::string{"//$FOCUSED/"} + button;
        }
    }

    TEST_CLASS (DiscardPromptTest)
    {
        public
        :
        // Nothing edited: the action runs at once, and no question opens
        TEST_METHOD(runsAtOnceWithoutEdits)
        {
            DiscardPrompt prompt;
            auto runs = 0;
            const auto changed = prompt.request(false, [&runs]
            {
                ++runs;
                return true;
            });
            Assert::IsTrue(changed, L"the action's result", LINE_INFO());
            Assert::AreEqual(1, runs, L"ran", LINE_INFO());
            Assert::IsFalse(prompt.isOpen(), L"no question", LINE_INFO());
        }

        // Edited: the action waits for the answer, runs once the edits are let go, and draw() tells of its change
        TEST_METHOD(asksBeforeItDropsEdits)
        {
            PromptDriver driver;
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemClick("Open");
                IM_CHECK(driver.runs == 0);
                IM_CHECK(driver.prompt.isOpen());
                ctx->ItemClick(inPrompt(DiscardPrompt::Discard).c_str());
                IM_CHECK(driver.runs == 1);
                IM_CHECK(driver.changes == 1);
                IM_CHECK(!driver.prompt.isOpen());
            });
            Assert::IsTrue(passed, L"asked, then ran", LINE_INFO());
        }

        // Cancel keeps the scene: the action never runs, and the next request asks again
        TEST_METHOD(keepsTheSceneOnCancel)
        {
            PromptDriver driver;
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemClick("Open");
                ctx->ItemClick(inPrompt(DiscardPrompt::Keep).c_str());
                IM_CHECK(driver.runs == 0);
                IM_CHECK(!driver.prompt.isOpen());
                ctx->ItemClick("Open");
                IM_CHECK(driver.prompt.isOpen());
                ctx->ItemClick(inPrompt(DiscardPrompt::Discard).c_str());
                IM_CHECK(driver.runs == 1);
            });
            Assert::IsTrue(passed, L"kept, then asked again", LINE_INFO());
        }
    };
}
