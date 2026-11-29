#include "color_picker.h"
#include "stdafx.h"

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

    bool colorPicker(const char* label, Color& color, const bool chromaticityOnly)
    {
        ImGui::PushID(label);
        auto changed = false;

        const auto swatch = toFloats(swatchColor(color, chromaticityOnly));
        ImGui::ColorButton(
            "##swatch", ImVec4(swatch[0], swatch[1], swatch[2], 1.f), ImGuiColorEditFlags_NoTooltip,
            ImVec2(ImGui::GetFrameHeight() * 2.f, ImGui::GetFrameHeight())
        );
        ImGui::SameLine();
        auto space = static_cast<int>(color.space);
        if (ImGui::Combo(label, &space, SpaceNames.data(), static_cast<int>(SpaceNames.size())))
        {
            color = convertColor(color, static_cast<ColorSpace>(space));
            changed = true;
        }

        auto values = toFloats(color.values);
        switch (color.space)
        {
        case ColorSpace::SRGB:
            changed |= ImGui::ColorEdit3("sRGB", values.data(), ImGuiColorEditFlags_Float);
            break;
        case ColorSpace::LinearSRGB:
            changed |= ImGui::DragFloat3("R, G, B", values.data(), 0.005f, 0.f, FLT_MAX, "%.3f");
            break;
        case ColorSpace::XYZ:
            changed |= ImGui::DragFloat3("X, Y, Z", values.data(), 0.005f, 0.f, FLT_MAX, "%.3f");
            break;
        case ColorSpace::XyY:
            changed |= ImGui::DragFloat2("x, y", values.data(), 0.001f, 0.f, 1.f, "%.4f");
            if (!chromaticityOnly)
            {
                changed |= ImGui::DragFloat("Y", &values[2], 0.005f, 0.f, FLT_MAX, "%.3f");
            }
            break;
        case ColorSpace::HSV:
            changed |= ImGui::DragFloat("Hue", &values[0], 1.f, 0.f, 360.f, "%.0f deg");
            changed |= ImGui::SliderFloat("Saturation", &values[1], 0.f, 1.f, "%.3f");
            if (!chromaticityOnly)
            {
                changed |= ImGui::DragFloat("Value", &values[2], 0.005f, 0.f, FLT_MAX, "%.3f");
            }
            break;
        case ColorSpace::Blackbody:
            changed |= ImGui::SliderFloat(
                "Temperature", &values[0], static_cast<float>(MinKelvin), static_cast<float>(MaxKelvin), "%.0f K",
                ImGuiSliderFlags_Logarithmic
            );
            break;
        case ColorSpace::D65:
            ImGui::TextDisabled("CIE daylight, about 6500 K");
            break;
        case ColorSpace::IlluminantA:
            ImGui::TextDisabled("CIE tungsten light, about 2856 K");
            break;
        }
        if (changed)
        {
            color.values = fromFloats(values);
        }
        if (chromaticityOnly && ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("Only the colour's hue and saturation count: the brightness sets how bright it is");
        }
        ImGui::PopID();
        return changed;
    }
}
