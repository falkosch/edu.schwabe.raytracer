#include "color_picker.h"
#include "stdafx.h"

#include "SpectrumBars.h"
#include "property_row.h"

#include <imgui.h>
#include <logging.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr std::array SpaceNames{
            "sRGB", "Linear sRGB", "CIE XYZ", "CIE xyY", "HSV", "Blackbody", "Illuminant D65", "Illuminant A", "Lamp",
            "Narrow band", "Spectrum", "Emission"
        };

        // The spectrum's curve: as high as these many rows, its values set to the nearest thousandth
        constexpr auto CurveRows = 5.f;
        constexpr auto CurveResolution = static_cast<Float>(1000);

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

        // A light's chromaticity, and its correlated colour temperature where it lies near the blackbodies' (within
        // 0.01 in xy: whites)
        [[nodiscard]] std::string readoutOf(const Float3& xyz)
        {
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
                    all[index] = readoutOf(lampXYZ(static_cast<raytracer::spectral::Lamp>(index)));
                }
                return all;
            }();
            return readouts[static_cast<ASizeT>(lamp)];
        }

        // A measured emission's readout, kept for its table (not for every frame either): the tables shown lately,
        // forgotten once there are many (a dragged curve makes a table per frame)
        [[nodiscard]] const std::string& emissionReadout(const std::shared_ptr<const SpectrumTable>& table)
        {
            constexpr ASizeT Kept = 64;
            static std::map<std::shared_ptr<const SpectrumTable>, std::string> readouts;
            if (const auto found = readouts.find(table); found != readouts.end())
            {
                return found->second;
            }
            if (readouts.size() >= Kept)
            {
                readouts.clear();
            }
            return readouts.emplace(table, readoutOf(emissionXYZ(*table))).first->second;
        }

        // The spectrum files of data/spectra or, for emissions, of data/emissions, listed the first time their rows
        // show (as the explorer lists its meshes, textures and gobos once)
        [[nodiscard]] const std::vector<std::string>& spectrumNames(const bool emission)
        {
            static const auto spectra = spectrumFiles(SpectraDirectory);
            static const auto emissions = spectrumFiles(EmissionsDirectory);
            return emission ? emissions : spectra;
        }

        // The labels of a directory's files, in their order: each file's first comment line ("TCS09 strong red"),
        // else its name
        [[nodiscard]] std::vector<std::string>
        labelsOf(const std::vector<std::string>& names, const std::string_view directory)
        {
            std::vector<std::string> labels;
            for (const auto& name : names)
            {
                labels.push_back(spectrumFileLabel(name, directory));
            }
            return labels;
        }

        [[nodiscard]] const std::vector<std::string>& spectrumLabels(const bool emission)
        {
            static const auto spectra = labelsOf(spectrumNames(false), SpectraDirectory);
            static const auto emissions = labelsOf(spectrumNames(true), EmissionsDirectory);
            return emission ? emissions : spectra;
        }

        // The label of a file's table, or its name where it isn't listed
        [[nodiscard]] std::string spectrumLabelOf(const std::string& file, const bool emission)
        {
            const auto& names = spectrumNames(emission);
            const auto found = std::ranges::find(names, file);
            return found == names.end() ? file : spectrumLabels(emission)[static_cast<ASizeT>(found - names.begin())];
        }

        // The width left for a row's values before a button with the label after them
        [[nodiscard]] float roomBefore(const char* button)
        {
            const auto room =
                ImGui::GetContentRegionAvail().x - buttonWidth(button) - ImGui::GetStyle().ItemSpacing.x;
            return std::max(room, 1.f);
        }

        // A parametric spectrum's rows: a band's peak, width and height, an edge's wavelength, width and its values
        // below and above it, each with a button that removes it, and the buttons that add one. Whether it changed
        [[nodiscard]] bool shapeRows(SpectrumShape& shape)
        {
            auto changed = false;
            std::optional<ASizeT> removed;
            for (auto index = Zero<ASizeT>(); index < shape.bands.size(); ++index)
            {
                auto& band = shape.bands[index];
                ImGui::PushID(static_cast<int>(index));
                propertyRow(std::format("Band {}", index + 1).c_str(),
                            "A Gaussian band: its peak wavelength in nm, its full width at half maximum in nm (at "
                            "least 2 nm; a line is a narrow band's) and its height at the peak");
                ImGui::SetNextItemWidth(roomBefore("Remove"));
                std::array shown{static_cast<float>(band.peak), static_cast<float>(band.width),
                                 static_cast<float>(band.height)};
                if (ImGui::DragFloat3("##band", shown.data(), 0.5f, 0.f, FLT_MAX, "%.1f"))
                {
                    band = SpectralBand{
                        std::max(static_cast<Float>(shown[0]), One<Float>()),
                        std::max(static_cast<Float>(shown[1]), SpectralBand::MinWidth),
                        std::max(static_cast<Float>(shown[2]), Zero<Float>())
                    };
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Remove"))
                {
                    removed = index;
                }
                ImGui::PopID();
            }
            if (removed)
            {
                shape.bands.erase(shape.bands.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
                removed.reset();
            }
            for (auto index = Zero<ASizeT>(); index < shape.edges.size(); ++index)
            {
                auto& edge = shape.edges[index];
                ImGui::PushID(static_cast<int>(shape.bands.size() + index));
                propertyRow(std::format("Edge {}", index + 1).c_str(),
                            "A logistic step: halfway at its wavelength in nm, its width in nm from a tenth of the "
                            "step to nine tenths (0: a sharp step), the values below and above it (a cut-on filter's "
                            "edge rises, a cut-off filter's falls)");
                ImGui::SetNextItemWidth(roomBefore("Remove"));
                std::array shown{static_cast<float>(edge.wavelength), static_cast<float>(edge.width),
                                 static_cast<float>(edge.below), static_cast<float>(edge.above)};
                if (ImGui::DragFloat4("##edge", shown.data(), 0.5f, 0.f, FLT_MAX, "%.2f"))
                {
                    edge = SpectralEdge{
                        std::max(static_cast<Float>(shown[0]), One<Float>()),
                        std::max(static_cast<Float>(shown[1]), Zero<Float>()),
                        std::max(static_cast<Float>(shown[2]), Zero<Float>()),
                        std::max(static_cast<Float>(shown[3]), Zero<Float>())
                    };
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Remove"))
                {
                    removed = index;
                }
                ImGui::PopID();
            }
            if (removed)
            {
                shape.edges.erase(shape.edges.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
            }
            propertyRow("");
            if (ImGui::Button("Add band"))
            {
                shape.bands.emplace_back();
                changed = true;
            }
            sameLineIfFits(buttonWidth("Add edge"));
            if (ImGui::Button("Add edge"))
            {
                shape.edges.emplace_back();
                changed = true;
            }
            return changed;
        }

        // A colour of the table in the space of the rows (Spectrum or Emission)
        [[nodiscard]] Color colorOf(std::shared_ptr<const SpectrumTable> table, const bool emission) noexcept
        {
            return emission ? Color::ofEmission(std::move(table)) : Color::ofSpectrum(std::move(table));
        }

        // The table's curve as bars, editable with the mouse: a click sets the bar under the cursor to the height
        // there, a drag each bar the cursor passes to the height of its way there since the frame before. 0 at the
        // bottom, at the top 1 or the highest value, which stays while the button is held. Whether a value changed
        [[nodiscard]] bool curveRows(const SpectrumTable& table, std::vector<Float>& values)
        {
            propertyRow("", "The values from 380 to 780 nm, 0 at the bottom, 1 at the top (or the highest value): a "
                            "click sets the value under the cursor, a drag the values along its way");
            const auto width = std::max(ImGui::GetContentRegionAvail().x, ImGui::GetFrameHeight());
            const auto height = CurveRows * ImGui::GetFrameHeight();
            const auto origin = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##curve", ImVec2(width, height));
            const auto id = ImGui::GetItemID();
            const auto active = ImGui::IsItemActive();
            const auto bars = SpectrumBars(table, origin.x, width);
            const auto [begin, end] = bars.range();
            auto highest = 1.f;
            for (auto index = begin; index < end; ++index)
            {
                highest = std::max(highest, static_cast<float>(values[index]));
            }
            auto* storage = ImGui::GetStateStorage();
            if (ImGui::IsItemActivated())
            {
                storage->SetFloat(id, highest);
            }
            const auto scale = active ? storage->GetFloat(id, highest) : highest;

            auto changed = false;
            const auto& io = ImGui::GetIO();
            if (active && begin < end)
            {
                // from where the cursor was the frame before (where it was pressed, at the click)
                const auto to = io.MousePos;
                const auto from =
                    ImGui::IsItemActivated() ? to : ImVec2(to.x - io.MouseDelta.x, to.y - io.MouseDelta.y);
                // by value: std::minmax of temporaries returns references to them
                const auto start = bars.at(from.x);
                const auto now = bars.at(to.x);
                const auto low = std::min(start, now);
                const auto high = std::max(start, now);
                for (auto index = low; index <= high; ++index)
                {
                    // the way's height at the bar's middle, the cursor's own where it stays within one bar
                    const auto [left, right] = bars.edges(index);
                    const auto share = low == high || to.x == from.x
                                           ? 1.f
                                           : std::clamp((0.5f * (left + right) - from.x) / (to.x - from.x), 0.f,
                                                        1.f);
                    const auto y = from.y + share * (to.y - from.y);
                    const auto level = std::clamp((origin.y + height - y) / height, 0.f, 1.f) * scale;
                    const auto value = std::round(static_cast<Float>(level) * CurveResolution) / CurveResolution;
                    if (values[index] != value)
                    {
                        values[index] = value;
                        changed = true;
                    }
                }
            }

            const auto hovered = ImGui::IsItemHovered() || active;
            const auto pointed = hovered && begin < end ? bars.at(io.MousePos.x) : end;
            auto* draw = ImGui::GetWindowDrawList();
            const auto bottom = origin.y + height;
            draw->AddRectFilled(origin, ImVec2(origin.x + width, bottom), ImGui::GetColorU32(ImGuiCol_FrameBg),
                                ImGui::GetStyle().FrameRounding);
            for (auto index = begin; index < end; ++index)
            {
                auto [left, right] = bars.edges(index);
                // a gap between bars where they are wide enough
                right = right - left > 3.f ? right - 1.f : right;
                const auto top = bottom - std::min(static_cast<float>(values[index]) / scale, 1.f) * height;
                draw->AddRectFilled(
                    ImVec2(left, top), ImVec2(right, bottom),
                    ImGui::GetColorU32(index == pointed ? ImGuiCol_PlotHistogramHovered : ImGuiCol_PlotHistogram)
                );
            }
            if (scale > 1.f)
            {
                // where 1 lies
                const auto one = bottom - height / scale;
                draw->AddLine(ImVec2(origin.x, one), ImVec2(origin.x + width, one),
                              ImGui::GetColorU32(ImGuiCol_TextDisabled));
            }
            if (pointed < end)
            {
                ImGui::SetTooltip("%s", (values.size() > 1 ? std::format("{:g} nm: {:.3f}", bars.wavelengthOf(pointed),
                                                                         values[pointed])
                                                           : std::format("{:.3f} at every wavelength", values[pointed]))
                                            .c_str());
            }
            return changed;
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

    bool spectrumFileRow(
        const char* label, std::shared_ptr<const SpectrumTable>& spectrum, const std::string& help
    )
    {
        const auto& names = spectrumNames(false);
        const auto& labels = spectrumLabels(false);
        const auto shown = !spectrum               ? std::string{"(none)"}
                           : spectrum->file.empty() ? std::string{"(in the scene)"}
                                                    : spectrumLabelOf(spectrum->file, false);
        propertyRow(label, help);
        ImGui::PushID(label);
        ImGui::SetNextItemWidth(
            std::max(std::min(comboWidth(labels), ImGui::GetContentRegionAvail().x), ImGui::GetFrameHeight())
        );
        auto changed = false;
        if (ImGui::BeginCombo("##value", shown.c_str()))
        {
            for (auto index = Zero<ASizeT>(); index < names.size(); ++index)
            {
                const auto selected = spectrum && spectrum->file == names[index];
                if (!ImGui::Selectable((labels[index] + "###" + names[index]).c_str(), selected) || selected)
                {
                    continue;
                }
                if (auto loaded = loadSpectrumFile(names[index], SpectraDirectory))
                {
                    spectrum = std::move(*loaded);
                    changed = true;
                }
                else
                {
                    logging::scope("UI").error([message = loaded.error()] { return message; });
                }
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();
        return changed;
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
        case ColorSpace::Spectrum:
        case ColorSpace::Emission:
        {
            const auto emission = color.space == ColorSpace::Emission;
            if (emission)
            {
                propertyRow("Emission", "A light's measured spectral power by wavelength, at luminance 1 (a light's, "
                                        "an emissive material's, the ambient light's or the background's brightness "
                                        "sets the amount; a reflectance takes its colour): a file of data/emissions (a "
                                        "wavelength in nm and a value per line), or values written into the scene "
                                        "(another colour picked as an emission)");
            }
            else
            {
                propertyRow("Spectrum", "A measured reflectance or transmittance by wavelength, its colour the one "
                                        "under D65: a file of data/spectra (a wavelength in nm and a value per line), "
                                        "or values written into the scene (another colour picked as a spectrum)");
            }
            const auto& names = spectrumNames(emission);
            const auto& labels = spectrumLabels(emission);
            constexpr auto Parametric = "Bands and edges";
            const auto shaped = color.spectrum && color.spectrum->shape;
            const auto shown = color.spectrum && !color.spectrum->file.empty()
                                   ? spectrumLabelOf(color.spectrum->file, emission)
                                   : std::string{shaped ? Parametric : "(in the scene)"};
            ImGui::SetNextItemWidth(std::max(std::min(comboWidth(labels), ImGui::GetContentRegionAvail().x),
                                             ImGui::GetFrameHeight()));
            if (ImGui::BeginCombo("##file", shown.c_str()))
            {
                // a parametric spectrum: an emitter's band, a filter's cut-on edge to start with
                if (ImGui::Selectable(Parametric, shaped) && !shaped)
                {
                    auto shape = SpectrumShape{};
                    if (emission)
                    {
                        shape.bands.emplace_back();
                    }
                    else
                    {
                        shape.edges.emplace_back();
                    }
                    color = colorOf(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(std::move(shape))),
                                    emission);
                    changed = true;
                }
                for (auto index = Zero<ASizeT>(); index < names.size(); ++index)
                {
                    const auto& name = names[index];
                    const auto selected = color.spectrum && color.spectrum->file == name;
                    // the label shown, the file's name the item's id
                    if (!ImGui::Selectable((labels[index] + "###" + name).c_str(), selected) || selected)
                    {
                        continue;
                    }
                    if (auto loaded = loadSpectrumFile(name, emission ? EmissionsDirectory : SpectraDirectory))
                    {
                        color = colorOf(std::move(*loaded), emission);
                        changed = true;
                    }
                    else
                    {
                        logging::scope("UI").error([message = loaded.error()] { return message; });
                    }
                }
                ImGui::EndCombo();
            }
            if (!color.spectrum || color.spectrum->values.empty())
            {
                break;
            }
            if (auto shape = color.spectrum->shape; shape && shapeRows(*shape))
            {
                color = colorOf(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(std::move(*shape))),
                                emission);
                changed = true;
            }
            // an edited table is the scene's own, no longer the file's
            if (auto curve = color.spectrum->values; curveRows(*color.spectrum, curve))
            {
                auto own = SpectrumTable{{}, color.spectrum->first, color.spectrum->step, std::move(curve)};
                color = colorOf(std::make_shared<const SpectrumTable>(std::move(own)), emission);
                changed = true;
            }
            const auto& table = *color.spectrum;
            propertyRow("");
            if (emission)
            {
                ImGui::TextDisabled("%s", emissionReadout(color.spectrum).c_str());
            }
            else
            {
                const auto xyY = xyzToXyY(toXYZ(color));
                ImGui::TextDisabled(
                    "%s", std::format("x {:.4f}, y {:.4f}, Y {:.3f} under D65", x(xyY), y(xyY), z(xyY)).c_str()
                );
            }
            const auto extent = table.values.size() > 1
                                    ? std::format("{} values from {:g} nm every {:g} nm", table.values.size(),
                                                  table.first, table.step)
                                    : std::format("{:g} at every wavelength", table.values.front());
            propertyRow("");
            ImGui::TextDisabled("%s", extent.c_str());
            break;
        }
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
