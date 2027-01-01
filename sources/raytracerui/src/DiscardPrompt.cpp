#include "stdafx.h"

#include "DiscardPrompt.h"

#include <imgui.h>

#include <utility>

namespace raytracerui
{
    bool DiscardPrompt::request(const bool edited, Action action)
    {
        if (!edited)
        {
            return action();
        }
        pending = std::move(action);
        opening = true;
        return false;
    }

    bool DiscardPrompt::draw()
    {
        if (opening)
        {
            ImGui::OpenPopup(Title);
            opening = false;
        }
        auto changed = false;
        if (ImGui::BeginPopupModal(Title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("The scene has edits that aren't saved.");
            if (ImGui::Button(Discard))
            {
                // (the action may ask again: taken out first)
                const auto action = std::exchange(pending, nullptr);
                ImGui::CloseCurrentPopup();
                changed = action && action();
            }
            ImGui::SameLine();
            if (ImGui::Button(Keep) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                pending = nullptr;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        return changed;
    }

    bool DiscardPrompt::isOpen() const noexcept
    {
        return static_cast<bool>(pending);
    }
}
