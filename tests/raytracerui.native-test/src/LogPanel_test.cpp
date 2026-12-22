#include "raytracerui_tests.h"

#include <LogPanel.h>

#include <imgui.h>

#include <cmath>
#include <string>
#include <string_view>

namespace raytracerui::test
{
    namespace
    {
        using logging::LogLevel;

        // An ImGui context without a window or renderer, in which the panel draws in a window as the UI's
        class LogPanelFrames
        {
        public:
            LogPanelFrames()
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

            ~LogPanelFrames()
            {
                ImGui::DestroyContext();
            }

            LogPanelFrames(const LogPanelFrames&) = delete;
            LogPanelFrames& operator=(const LogPanelFrames&) = delete;

            // The scrolling follows a frame after the rows: three frames show them where they end up
            void draw(LogPanel& panel, logging::DisplayBuffer& buffer, const int frames = 3)
            {
                for (auto frame = 0; frame < frames; ++frame)
                {
                    ImGui::GetIO().DeltaTime = 1.f / 60.f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(10.f, 500.f));
                    ImGui::SetNextWindowSize(ImVec2(600.f, 300.f));
                    if (ImGui::Begin("Log (F4)"))
                    {
                        panel.draw(buffer);
                    }
                    lineHeight = ImGui::GetTextLineHeightWithSpacing();
                    ImGui::End();
                    ImGui::Render();
                }
            }

            // From a line of text to the next, as the frames drew them
            float lineHeight{};

            // The child window the rows scroll in
            [[nodiscard]] const ImGuiWindow* scrolling() const
            {
                for (const auto* window : ImGui::GetCurrentContext()->Windows)
                {
                    if (std::string_view{window->Name}.find("LogScroll") != std::string_view::npos)
                    {
                        return window;
                    }
                }
                return nullptr;
            }
        };

        void assertRow(const logging::DisplayLine& row, const LogLevel level, const std::string_view text)
        {
            Assert::IsTrue(row.level == level, L"level", LINE_INFO());
            Assert::AreEqual(std::string{text}, row.text, L"text", LINE_INFO());
        }
    }

    TEST_CLASS(LogPanelTest)
    {
    public:
        TEST_METHOD(theBuffersRevisionCountsPushesAndClears)
        {
            logging::DisplayBuffer buffer;
            const auto empty = buffer.revision();
            buffer.push({LogLevel::Info, "first"});
            const auto pushed = buffer.revision();
            Assert::IsTrue(pushed != empty, L"a push", LINE_INFO());
            Assert::AreEqual(std::size_t{1}, buffer.snapshot().size(), L"one line", LINE_INFO());
            Assert::IsTrue(buffer.revision() == pushed, L"a snapshot changes nothing", LINE_INFO());
            buffer.clear();
            Assert::IsTrue(buffer.revision() != pushed, L"a clear", LINE_INFO());
            Assert::AreEqual(std::size_t{0}, buffer.snapshot().size(), L"no lines", LINE_INFO());
        }

        TEST_METHOD(takesTheLinesOnlyWhenTheBufferChanged)
        {
            logging::DisplayBuffer buffer;
            LogPanel panel;
            Assert::IsFalse(panel.refresh(buffer), L"an empty buffer", LINE_INFO());
            Assert::IsTrue(panel.rows().empty(), L"no rows", LINE_INFO());

            buffer.push({LogLevel::Info, "first"});
            Assert::IsTrue(panel.refresh(buffer), L"a line pushed", LINE_INFO());
            Assert::AreEqual(std::size_t{1}, panel.rows().size(), L"one row", LINE_INFO());
            assertRow(panel.rows()[0], LogLevel::Info, "first");

            // the rows stay the ones they are: no new copy
            const auto* const kept = panel.rows().data();
            Assert::IsFalse(panel.refresh(buffer), L"nothing since", LINE_INFO());
            Assert::IsTrue(panel.rows().data() == kept, L"the same rows", LINE_INFO());

            buffer.push({LogLevel::Warn, "second"});
            Assert::IsTrue(panel.refresh(buffer), L"another line", LINE_INFO());
            Assert::AreEqual(std::size_t{2}, panel.rows().size(), L"two rows", LINE_INFO());
            assertRow(panel.rows()[1], LogLevel::Warn, "second");

            buffer.clear();
            Assert::IsTrue(panel.refresh(buffer), L"cleared", LINE_INFO());
            Assert::IsTrue(panel.rows().empty(), L"no rows left", LINE_INFO());
            Assert::IsFalse(panel.refresh(buffer), L"nothing since the clear", LINE_INFO());
        }

        // A message with line breaks draws as its lines below each other: each is a row of the message's level, the
        // break at a message's end adds none (as ImGui's text, which the panel drew such a message with, has it)
        TEST_METHOD(aMessageOfSeveralLinesIsARowPerLine)
        {
            logging::DisplayBuffer buffer;
            buffer.push({LogLevel::Error, "one\ntwo\n\nfour"});
            buffer.push({LogLevel::Info, "plain"});
            buffer.push({LogLevel::Warn, "ends with a break\n"});
            buffer.push({LogLevel::Info, ""});
            buffer.push({LogLevel::Info, "\n"});
            LogPanel panel;
            Assert::IsTrue(panel.refresh(buffer), L"the lines", LINE_INFO());

            const auto& rows = panel.rows();
            Assert::AreEqual(std::size_t{8}, rows.size(), L"rows", LINE_INFO());
            assertRow(rows[0], LogLevel::Error, "one");
            assertRow(rows[1], LogLevel::Error, "two");
            assertRow(rows[2], LogLevel::Error, "");
            assertRow(rows[3], LogLevel::Error, "four");
            assertRow(rows[4], LogLevel::Info, "plain");
            assertRow(rows[5], LogLevel::Warn, "ends with a break");
            assertRow(rows[6], LogLevel::Info, "");
            assertRow(rows[7], LogLevel::Info, "");
        }

        // More rows than fit, some from messages of several lines: every row is as high as a line (what the clipper
        // that draws the rows in view needs), and the view stays at the end while lines come
        TEST_METHOD(drawsRowsOfOneHeightAndFollowsNewLines)
        {
            LogPanelFrames frames;
            logging::DisplayBuffer buffer;
            for (auto line = 0; line < 3000; ++line)
            {
                buffer.push({LogLevel::Info, "line " + std::to_string(line) + "\nand its second line"});
            }
            LogPanel panel;
            frames.draw(panel, buffer);

            Assert::AreEqual(std::size_t{6000}, panel.rows().size(), L"rows", LINE_INFO());
            const auto* const scrolling = frames.scrolling();
            Assert::IsNotNull(scrolling, L"the scrolling child", LINE_INFO());
            Assert::IsTrue(frames.lineHeight > 0.f, L"a line's height", LINE_INFO());
            Assert::IsTrue(
                std::abs(scrolling->ContentSize.y - 6000.f * frames.lineHeight) <= frames.lineHeight,
                L"the rows' height", LINE_INFO()
            );
            Assert::IsTrue(scrolling->ScrollMax.y > 0.f, L"more rows than fit", LINE_INFO());
            Assert::AreEqual(scrolling->ScrollMax.y, scrolling->Scroll.y, 0.5f, L"at the end", LINE_INFO());
            const auto before = scrolling->ScrollMax.y;

            buffer.push({LogLevel::Error, "a failure\nwith its reason"});
            frames.draw(panel, buffer);
            Assert::AreEqual(std::size_t{6002}, panel.rows().size(), L"rows with the new ones", LINE_INFO());
            Assert::IsTrue(scrolling->ScrollMax.y > before, L"further to scroll", LINE_INFO());
            Assert::AreEqual(scrolling->ScrollMax.y, scrolling->Scroll.y, 0.5f, L"still at the end", LINE_INFO());

            // the button above the rows clears the buffer; cleared here as it does
            buffer.clear();
            frames.draw(panel, buffer);
            Assert::IsTrue(panel.rows().empty(), L"cleared", LINE_INFO());
            Assert::AreEqual(0.f, scrolling->ScrollMax.y, 0.5f, L"nothing to scroll", LINE_INFO());
        }
    };
}
