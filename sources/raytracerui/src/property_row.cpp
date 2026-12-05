#include "property_row.h"
#include "stdafx.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>

namespace raytracerui
{
    namespace
    {
        [[nodiscard]] float fitted(const float textWidth)
        {
            // the text between the frame's padding, and the arrow button
            const auto& style = ImGui::GetStyle();
            const auto width = textWidth + 2.f * style.FramePadding.x + ImGui::GetFrameHeight();
            return std::min(width, ImGui::GetContentRegionAvail().x);
        }
    }

    void propertyRow(const char* label, const std::string& help)
    {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        tooltip(help);
        ImGui::TableSetColumnIndex(1);
        ImGui::SetNextItemWidth(-FLT_MIN);
    }

    float comboWidth(const std::span<const char* const> names)
    {
        auto widest = 0.f;
        for (const auto* name : names)
        {
            widest = std::max(widest, ImGui::CalcTextSize(name).x);
        }
        return fitted(widest);
    }

    float comboWidth(const std::span<const std::string> names)
    {
        auto widest = ImGui::CalcTextSize("(none)").x;
        for (const auto& name : names)
        {
            widest = std::max(widest, ImGui::CalcTextSize(name.c_str()).x);
        }
        return fitted(widest);
    }

    void sameLineIfFits(const float width)
    {
        // after an item the cursor starts the next line: the room left there ends at the right edge
        if (const auto right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
            ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= right)
        {
            ImGui::SameLine();
        }
    }

    float buttonWidth(const char* label)
    {
        return ImGui::CalcTextSize(label, nullptr, true).x + 2.f * ImGui::GetStyle().FramePadding.x;
    }

    float checkboxWidth(const char* label)
    {
        const auto& style = ImGui::GetStyle();
        return ImGui::GetFrameHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x;
    }

    void tooltip(const std::string& text)
    {
        if (!text.empty() && ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.f);
            ImGui::TextUnformatted(text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
}
