#include "color_picker.h"
#include "stdafx.h"

#include "property_row.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr std::array SpaceNames{
            "sRGB", "Linear sRGB", "CIE XYZ", "CIE xyY", "HSV", "Blackbody", "Illuminant D65", "Illuminant A"
        };

        std::array<float, 3> toFloats(const Vector3& values)
        {
            return {static_cast<float>(values[0]), static_cast<float>(values[1]), static_cast<float>(values[2])};
        }

        Vector3 fromFloats(const std::array<float, 3>& values)
        {
            return {static_cast<Float>(values[0]), static_cast<Float>(values[1]), static_cast<Float>(values[2])};
        }
    }

    Vector3 swatchColor(const Color& color, const bool chromaticityOnly)
    {
        auto rgb = chromaticityOnly ? unitLuminanceColor(color) : toLinearSRGB(color);
        if (chromaticityOnly)
        {
            if (const auto maximum = std::max({rgb[0], rgb[1], rgb[2]}); maximum > Zero<Float>())
            {
                rgb = {rgb[0] / maximum, rgb[1] / maximum, rgb[2] / maximum};
            }
        }
        for (auto& channel : rgb)
        {
            channel = std::clamp(channel, Zero<Float>(), One<Float>());
        }
        return linearToSRGB(rgb);
    }

    void swatch(const Color& color, const bool chromaticityOnly)
    {
        const auto shown = toFloats(swatchColor(color, chromaticityOnly));
        const auto height = ImGui::GetTextLineHeight();
        const auto padding = ImGui::GetStyle().FramePadding.y;
        // as high as the text of a frame next to it, and as far down
        const auto corner = ImGui::GetCursorScreenPos();
        const ImVec2 from{corner.x, corner.y + padding};
        const ImVec2 to{from.x + 2.f * height, from.y + height};
        const auto fill = ImGui::GetColorU32(ImVec4(shown[0], shown[1], shown[2], 1.f));
        ImGui::GetWindowDrawList()->AddRectFilled(from, to, fill);
        ImGui::Dummy(ImVec2(2.f * height, height + 2.f * padding));
    }

    bool colorRows(const char* label, Color& color, const bool chromaticityOnly, const std::string& help)
    {
        ImGui::PushID(label);
        auto changed = false;

        propertyRow(label, help);
        auto space = static_cast<int>(color.space);
        // room for the swatch after it
        const auto swatchWidth = 2.f * ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.x;
        const auto room = ImGui::GetContentRegionAvail().x - swatchWidth;
        ImGui::SetNextItemWidth(std::max(std::min(comboWidth(SpaceNames), room), ImGui::GetFrameHeight()));
        if (ImGui::Combo("##space", &space, SpaceNames.data(), static_cast<int>(SpaceNames.size())))
        {
            color = convertColor(color, static_cast<ColorSpace>(space));
            changed = true;
        }
        if (chromaticityOnly)
        {
            tooltip("Only the colour's hue and saturation count: the brightness sets how bright it is");
        }
        ImGui::SameLine();
        swatch(color, chromaticityOnly);

        // the space's values, under the colour
        ImGui::Indent();
        auto values = toFloats(color.values);
        auto edited = false;
        switch (color.space)
        {
        case ColorSpace::SRGB:
            propertyRow("sRGB");
            edited = ImGui::ColorEdit3("##values", values.data(), ImGuiColorEditFlags_Float);
            break;
        case ColorSpace::LinearSRGB:
            propertyRow("R, G, B");
            edited = ImGui::DragFloat3("##values", values.data(), 0.005f, 0.f, FLT_MAX, "%.3f");
            break;
        case ColorSpace::XYZ:
            propertyRow("X, Y, Z");
            edited = ImGui::DragFloat3("##values", values.data(), 0.005f, 0.f, FLT_MAX, "%.3f");
            break;
        case ColorSpace::XyY:
            propertyRow("x, y");
            edited = ImGui::DragFloat2("##values", values.data(), 0.001f, 0.f, 1.f, "%.4f");
            if (!chromaticityOnly)
            {
                propertyRow("Y");
                edited |= ImGui::DragFloat("##luminance", &values[2], 0.005f, 0.f, FLT_MAX, "%.3f");
            }
            break;
        case ColorSpace::HSV:
            propertyRow("Hue");
            edited = ImGui::DragFloat("##hue", &values[0], 1.f, 0.f, 360.f, "%.0f deg");
            propertyRow("Saturation");
            edited |= ImGui::SliderFloat("##saturation", &values[1], 0.f, 1.f, "%.3f");
            if (!chromaticityOnly)
            {
                propertyRow("Value");
                edited |= ImGui::DragFloat("##value", &values[2], 0.005f, 0.f, FLT_MAX, "%.3f");
            }
            break;
        case ColorSpace::Blackbody:
            propertyRow("Temperature");
            edited = ImGui::SliderFloat(
                "##temperature", &values[0], static_cast<float>(MinKelvin), static_cast<float>(MaxKelvin), "%.0f K",
                ImGuiSliderFlags_Logarithmic
            );
            break;
        case ColorSpace::D65:
            propertyRow("");
            ImGui::TextDisabled("CIE daylight, about 6500 K");
            break;
        case ColorSpace::IlluminantA:
            propertyRow("");
            ImGui::TextDisabled("CIE tungsten light, about 2856 K");
            break;
        }
        ImGui::Unindent();
        if (edited)
        {
            color.values = fromFloats(values);
            changed = true;
        }
        ImGui::PopID();
        return changed;
    }
}
