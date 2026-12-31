#include "raytracerui_tests.h"

#include <slider_up_to_all.h>

#include <imgui.h>

#include <functional>
#include <utility>

namespace raytracerui::test
{
    namespace
    {
        // The slider in a window of an ImGui context without a renderer, driven by Dear ImGui Test Engine
        class SliderDriver
        {
        public:
            using Test = std::function<void(ImGuiTestContext*)>;

            ASizeT count{};
            int changes{};

            SliderDriver()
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

            ~SliderDriver()
            {
                ImGuiTestEngine_Stop(engine);
                ImGui::DestroyContext();
                ImGuiTestEngine_DestroyContext(engine);
            }

            SliderDriver(const SliderDriver&) = delete;
            SliderDriver& operator=(const SliderDriver&) = delete;

            // Whether the test passed
            [[nodiscard]] bool run(Test test)
            {
                current = std::move(test);
                auto* registered = IM_REGISTER_TEST(engine, "slider", "up to all");
                registered->UserData = this;
                registered->GuiFunc = [](ImGuiTestContext* ctx)
                {
                    auto& driver = *static_cast<SliderDriver*>(ctx->Test->UserData);
                    ImGui::SetNextWindowPos(ImVec2(10.f, 10.f));
                    ImGui::SetNextWindowSize(ImVec2(400.f, 100.f));
                    if (ImGui::Begin("Config"))
                    {
                        driver.changes += sliderUpToAll("Picks", driver.count) ? 1 : 0;
                    }
                    ImGui::End();
                };
                registered->TestFunc = [](ImGuiTestContext* ctx)
                {
                    ctx->SetRef("Config");
                    static_cast<SliderDriver*>(ctx->Test->UserData)->current(ctx);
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

        // A click on the slider at the share of its width
        void clickAt(ImGuiTestContext* const ctx, const float share)
        {
            const auto rect = ctx->ItemInfo("Picks").RectFull;
            ctx->MouseMoveToPos(ImVec2(rect.Min.x + 3.f + share * (rect.GetWidth() - 6.f), rect.GetCenter().y));
            ctx->MouseClick();
            // (Windows has a macro Yield)
            (ctx->Yield)(2);
        }
    }

    TEST_CLASS (SliderUpToAllTest)
    {
        public
        :
        // The fastest setting is at the left end, all (0) at the right one
        TEST_METHOD(goesFromOneToAll)
        {
            SliderDriver driver;
            driver.count = 32;
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                clickAt(ctx, 0.f);
                IM_CHECK(driver.count == 1);
                clickAt(ctx, 1.f);
                IM_CHECK(driver.count == 0);
                clickAt(ctx, 0.5f);
                IM_CHECK(driver.count > 20 && driver.count < 45);
                IM_CHECK(driver.changes == 3);
            });
            Assert::IsTrue(passed, L"the panel's checks", LINE_INFO());
        }

        // Typed numbers: any count, also beyond the slider's end; none is less than one
        TEST_METHOD(takesTypedCounts)
        {
            SliderDriver driver;
            const auto passed = driver.run([&](ImGuiTestContext* ctx)
            {
                ctx->ItemInputValue("Picks", 7);
                IM_CHECK(driver.count == 7);
                ctx->ItemInputValue("Picks", 200);
                IM_CHECK(driver.count == 200);
                ctx->ItemInputValue("Picks", -3);
                IM_CHECK(driver.count == 1);
            });
            Assert::IsTrue(passed, L"the panel's checks", LINE_INFO());
        }
    };
}
