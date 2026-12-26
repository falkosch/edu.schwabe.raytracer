#include "scene_combo.h"
#include "stdafx.h"

#include "tests/SceneCatalog.h"

#include <imgui.h>

#include <string_view>

namespace raytracerui
{
    bool sceneCombo(const char* label, int& index)
    {
        const auto catalog = sceneCatalog();
        const auto count = static_cast<int>(catalog.size());
        const auto* shown = index >= 0 && index < count ? catalog[static_cast<ASizeT>(index)].label : "";
        // as high as the list, where the window has room for it: the groups are seen at once
        if (!ImGui::BeginCombo(label, shown, ImGuiComboFlags_HeightLargest))
        {
            return false;
        }
        auto changed = false;
        const auto current = index;
        std::string_view group;
        for (auto scene = 0; scene < count; ++scene)
        {
            const auto& entry = catalog[static_cast<ASizeT>(scene)];
            if (group != entry.group)
            {
                group = entry.group;
                ImGui::SeparatorText(entry.group);
            }
            const auto selected = scene == current;
            if (ImGui::Selectable(entry.label, selected) && !selected)
            {
                index = scene;
                changed = true;
            }
            if (selected)
            {
                // the list opens at the shown scene, which the arrow keys go on from
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
        return changed;
    }
}
