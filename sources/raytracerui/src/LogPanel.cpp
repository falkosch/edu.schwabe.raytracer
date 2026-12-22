#include "LogPanel.h"
#include "stdafx.h"

#include <imgui.h>

#include <string>
#include <utility>

namespace raytracerui
{
    namespace
    {
        [[nodiscard]] ImVec4 levelColor(const logging::LogLevel level) noexcept
        {
            switch (level)
            {
            case logging::LogLevel::Error: return {1.0f, 0.3f, 0.3f, 1.0f};
            case logging::LogLevel::Warn: return {1.0f, 0.8f, 0.2f, 1.0f};
            default: return {0.8f, 0.8f, 0.8f, 1.0f};
            }
        }
    }

    void LogPanel::draw(logging::DisplayBuffer& buffer)
    {
        if (ImGui::Button("Clear"))
        {
            buffer.clear();
        }
        ImGui::Separator();

        ImGui::BeginChild("LogScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

        refresh(buffer);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step())
        {
            for (auto row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            {
                const auto& [level, text] = shown[static_cast<ASizeT>(row)];
                ImGui::PushStyleColor(ImGuiCol_Text, levelColor(level));
                ImGui::TextUnformatted(text.data(), text.data() + text.size());
                ImGui::PopStyleColor();
            }
        }

        // the clipper leaves the cursor after the last row
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        {
            ImGui::SetScrollHereY(1.0f);
        }

        ImGui::EndChild();
    }

    bool LogPanel::refresh(const logging::DisplayBuffer& buffer)
    {
        // before the snapshot: a line pushed in between comes with a later revision, and another look
        const auto current = buffer.revision();
        if (current == revision)
        {
            return false;
        }
        revision = current;

        auto lines = buffer.snapshot();
        shown.clear();
        shown.reserve(lines.size());
        for (auto& [level, text] : lines)
        {
            auto end = text.find('\n');
            if (end == std::string::npos)
            {
                shown.push_back({level, std::move(text)});
                continue;
            }
            // a message of several lines, as the text drew them: a row per line, none for the end of the last one
            auto start = Zero<ASizeT>();
            for (; end != std::string::npos; end = text.find('\n', start))
            {
                shown.push_back({level, text.substr(start, end - start)});
                start = end + One<ASizeT>();
            }
            if (start < text.size())
            {
                shown.push_back({level, text.substr(start)});
            }
        }
        return true;
    }

    const std::vector<logging::DisplayLine>& LogPanel::rows() const noexcept
    {
        return shown;
    }
}
