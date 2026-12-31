#include "slider_up_to_all.h"
#include "stdafx.h"

#include <algorithm>

#include <imgui.h>

namespace raytracerui
{
    bool sliderUpToAll(const char* const label, ASizeT& count)
    {
        constexpr auto All = 65;
        const auto isAll = count == Zero<ASizeT>();
        auto shown = isAll ? All : static_cast<int>(count);
        if (!ImGui::SliderInt(label, &shown, 1, All, isAll ? "all" : "%d"))
        {
            return false;
        }
        // (a larger number typed in stays one)
        count = shown == All ? Zero<ASizeT>() : static_cast<ASizeT>(std::max(shown, 1));
        return true;
    }
}
