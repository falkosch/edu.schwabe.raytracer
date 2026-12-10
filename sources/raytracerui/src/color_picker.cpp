#include "color_picker.h"
#include "stdafx.h"

#include "property_row.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr std::array SpaceNames{
            "sRGB", "Linear sRGB", "CIE XYZ", "CIE xyY", "HSV", "Blackbody", "Illuminant D65", "Illuminant A", "Lamp",
            "Narrow band"
        };

        // The lamps in their order (raytracer::spectral::Lamp), the CIE's by the types CIE 015:2018 names
        constexpr std::array LampLabels{
            "Sodium (low pressure)", "Mercury (low pressure)", "Neon",
            "F1 daylight fluorescent", "F2 cool white fluorescent", "F3 white fluorescent",
            "F4 warm white fluorescent", "F5 daylight fluorescent", "F6 lite white fluorescent",
            "F7 broad-band fluorescent", "F8 broad-band fluorescent", "F9 broad-band fluorescent",
            "F10 narrow-band fluorescent", "F11 narrow-band fluorescent", "F12 narrow-band fluorescent",
            "FL3.1 halophosphate fluorescent", "FL3.2 halophosphate fluorescent", "FL3.3 halophosphate fluorescent",
            "FL3.4 deluxe fluorescent", "FL3.5 deluxe fluorescent", "FL3.6 deluxe fluorescent",
            "FL3.7 three-band fluorescent", "FL3.8 three-band fluorescent", "FL3.9 three-band fluorescent",
            "FL3.10 three-band fluorescent", "FL3.11 three-band fluorescent", "FL3.12 multi-band fluorescent",
            "FL3.13 multi-band fluorescent", "FL3.14 multi-band fluorescent", "FL3.15 D65 simulator fluorescent",
            "HP1 high pressure sodium", "HP2 colour enhanced high pressure sodium", "HP3 metal halide",
            "HP4 metal halide", "HP5 metal halide",
            "LED-B1 phosphor LED", "LED-B2 phosphor LED", "LED-B3 phosphor LED", "LED-B4 phosphor LED",
            "LED-B5 phosphor LED", "LED-BH1 hybrid LED (phosphor and red)", "LED-RGB1 red, green and blue LEDs",
            "LED-V1 violet-pumped phosphor LED", "LED-V2 violet-pumped phosphor LED",
        };
        static_assert(LampLabels.size() == raytracer::spectral::LampCount);

        // A lamp's chromaticity, and its correlated colour temperature where it lies near the blackbodies' (within
        // 0.01 in xy: whites)
        [[nodiscard]] std::string readoutOf(const raytracer::spectral::Lamp lamp)
        {
            const auto xyz = lampXYZ(lamp);
            const auto xyY = xyzToXyY(xyz);
            const auto kelvin = correlatedColorTemperature(xyz);
            const auto blackbody = xyzToXyY(toXYZ(Color::blackbody(kelvin)));
            auto readout = std::format("x {:.4f}, y {:.4f}", x(xyY), y(xyY));
            if (std::hypot(x(xyY) - x(blackbody), y(xyY) - y(blackbody)) < static_cast<Float>(0.01))
            {
                readout += std::format(", about {:.0f} K", kelvin);
            }
            return readout;
        }

        // The lamp's readout, computed once for all lamps (the temperature is a search over the blackbodies: not for
        // every frame)
        [[nodiscard]] const std::string& lampReadout(const raytracer::spectral::Lamp lamp)
        {
            static const auto readouts = []
            {
                auto all = std::array<std::string, raytracer::spectral::LampCount>();
                for (auto index = Zero<ASizeT>(); index < all.size(); ++index)
                {
                    all[index] = readoutOf(static_cast<raytracer::spectral::Lamp>(index));
                }
                return all;
            }();
            return readouts[static_cast<ASizeT>(lamp)];
        }

        // The values as ImGui edits them
        [[nodiscard]] std::array<float, 3> toFloats(const Float3& values) noexcept
        {
            return {static_cast<float>(x(values)), static_cast<float>(y(values)), static_cast<float>(z(values))};
        }

        Float3 fromFloats(const std::array<float, 3>& values) noexcept
        {
            return Float3(static_cast<Float>(values[0]), static_cast<Float>(values[1]), static_cast<Float>(values[2]));
        }
    }

    Float3 swatchColor(const Color& color, const bool chromaticityOnly) noexcept
    {
        auto rgb = chromaticityOnly ? unitLuminanceColor(color) : toLinearSRGB(color);
        if (chromaticityOnly)
        {
            if (const auto maximum = max(rgb); maximum > Zero<Float>())
            {
                rgb = rgb / maximum;
            }
        }
        return linearToSRGB(clamp(rgb, Zero<Float3>(), One<Float3>()));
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

    const char* lampLabel(const raytracer::spectral::Lamp lamp) noexcept
    {
        const auto index = static_cast<ASizeT>(lamp);
        return index < LampLabels.size() ? LampLabels[index] : "";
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
        case ColorSpace::Lamp:
        {
            propertyRow("Lamp", "A gas discharge's lines (NIST's atomic spectra), or the CIE's fluorescent, high "
                                "pressure discharge and LED lamps (CIE 015:2018)");
            auto lamp = static_cast<int>(color.lamp);
            ImGui::SetNextItemWidth(std::max(std::min(comboWidth(LampLabels), ImGui::GetContentRegionAvail().x),
                                             ImGui::GetFrameHeight()));
            if (ImGui::Combo("##lamp", &lamp, LampLabels.data(), static_cast<int>(LampLabels.size())))
            {
                color.lamp = static_cast<raytracer::spectral::Lamp>(lamp);
                changed = true;
            }
            propertyRow("");
            ImGui::TextDisabled("%s", lampReadout(color.lamp).c_str());
            break;
        }
        case ColorSpace::NarrowBand:
            propertyRow("Peak", "The wavelength of the band's peak");
            edited = ImGui::DragFloat("##peak", &values[0], 0.5f, FLT_MIN, FLT_MAX, "%.1f nm");
            propertyRow("Width", "The band's full width at half its maximum: an LED's 10 to 50 nm, 0 for a line (a "
                                 "laser)");
            edited |= ImGui::DragFloat("##width", &values[1], 0.2f, 0.f, FLT_MAX, "%.1f nm");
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
