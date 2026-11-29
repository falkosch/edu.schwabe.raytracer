#include "SceneExplorer.h"
#include "stdafx.h"

#include "color_picker.h"

#include <commdlg.h>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>
#include <string>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr std::array LightTypeNames{"Point", "Sphere", "Box", "Directional"};
        constexpr std::array FaceLabels{"-x", "+x", "-y", "+y", "-z", "+z"};
        constexpr float Degrees = 180.f / 3.14159265f;

        const ImVec4 ErrorColor{1.f, 0.4f, 0.4f, 1.f};

        std::string lightLabel(const LightModel& light, const ASizeT index)
        {
            const auto& name = light.name.empty() ? "light " + std::to_string(index) : light.name;
            return name + "  (" + LightTypeNames[static_cast<ASizeT>(light.type)] + ")";
        }

        std::string formName(const FormModel& form)
        {
            switch (form.kind)
            {
            case FormKind::Sphere: return "sphere";
            case FormKind::Box: return form.boxMapping == BoxTextureMapping::Spherical ? "box, spherical mapping" : "box";
            case FormKind::Plane: return "plane";
            case FormKind::Mesh:
                return form.fit > Zero<Float>() ? std::format("mesh {}, fitted to {:g}", form.mesh, form.fit)
                                                 : "mesh " + form.mesh;
            }
            return {};
        }

        std::string objectLabel(const ObjectModel& object, const ASizeT index)
        {
            const auto& name = object.name.empty() ? "object " + std::to_string(index) : object.name;
            const auto kind = object.form.kind == FormKind::Mesh ? object.form.mesh : formName(object.form);
            return name + "  (" + kind + ")";
        }

        std::string vector(const Vector3& values)
        {
            return std::format("{:g}, {:g}, {:g}", values[0], values[1], values[2]);
        }

        std::string colorName(const Color& color)
        {
            switch (color.space)
            {
            case ColorSpace::SRGB: return "sRGB " + vector(color.values);
            case ColorSpace::LinearSRGB: return "linear sRGB " + vector(color.values);
            case ColorSpace::XYZ: return "XYZ " + vector(color.values);
            case ColorSpace::XyY: return "xyY " + vector(color.values);
            case ColorSpace::HSV: return "HSV " + vector(color.values);
            case ColorSpace::Blackbody: return std::format("blackbody {:g} K", color.values[0]);
            case ColorSpace::D65: return "illuminant D65";
            case ColorSpace::IlluminantA: return "illuminant A";
            }
            return {};
        }

        std::string channelText(const ChannelModel& channel)
        {
            switch (channel.kind)
            {
            case ChannelKind::Constant:
                return channel.color.space == ColorSpace::LinearSRGB && channel.color.values[0] == channel.color.values[1]
                           && channel.color.values[1] == channel.color.values[2]
                           ? std::format("{:g}", channel.color.values[0])
                           : colorName(channel.color);
            case ChannelKind::Texture:
                return "texture " + channel.texture + (channel.linear ? " (linear)" : "")
                    + (channel.wrap == TextureWrap::ClampV ? ", clamped at the poles"
                           : channel.wrap == TextureWrap::Clamp ? ", clamped" : "");
            case ChannelKind::Noise:
                return std::format(
                    "{} noise, {} octave{}", channel.noise == NoiseKind::Perlin ? "Perlin" : "Simplex", channel.octaves,
                    channel.octaves == 1 ? "" : "s"
                );
            case ChannelKind::Normals: return "surface normals";
            case ChannelKind::Product:
                {
                    std::string text;
                    for (const auto& factor : channel.factors)
                    {
                        text += (text.empty() ? "" : " times ") + channelText(factor);
                    }
                    return text;
                }
            }
            return {};
        }

        void swatch(const Color& color, const bool chromaticityOnly)
        {
            const auto shown = swatchColor(color, chromaticityOnly);
            ImGui::ColorButton(
                "##swatch", ImVec4(static_cast<float>(shown[0]), static_cast<float>(shown[1]), static_cast<float>(shown[2]), 1.f),
                ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFrameHeight() * 2.f, ImGui::GetTextLineHeight())
            );
            ImGui::SameLine();
        }

        bool dragFloat(const char* label, Float& value, const float speed, const float minimum, const float maximum,
                       const char* format)
        {
            auto shown = static_cast<float>(value);
            if (!ImGui::DragFloat(label, &shown, speed, minimum, maximum, format))
            {
                return false;
            }
            value = static_cast<Float>(shown);
            return true;
        }

        bool dragFloat3(const char* label, Vector3& values, const float speed, const float minimum, const float maximum,
                        const char* format)
        {
            std::array shown{static_cast<float>(values[0]), static_cast<float>(values[1]), static_cast<float>(values[2])};
            if (!ImGui::DragFloat3(label, shown.data(), speed, minimum, maximum, format))
            {
                return false;
            }
            values = {static_cast<Float>(shown[0]), static_cast<Float>(shown[1]), static_cast<Float>(shown[2])};
            return true;
        }

        // A brightness: the drag speed follows the value, so small and large values both tune finely
        bool dragBrightness(const char* label, Float& brightness)
        {
            const auto speed = std::max(0.0005f, static_cast<float>(brightness) * 0.01f);
            return dragFloat(label, brightness, speed, 0.f, FLT_MAX, "%.4g");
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

        // A scene file picked in the file dialog, or none
        std::optional<std::filesystem::path> pickSceneFile(const HWND owner, const bool save, const std::string& start)
        {
            std::array<char, MAX_PATH> filename{};
            std::ranges::copy(start.substr(0, filename.size() - 1), filename.begin());
            OPENFILENAMEA dialog{};
            dialog.lStructSize = sizeof(dialog);
            dialog.hwndOwner = owner;
            dialog.lpstrFilter = "Scene files (*.json)\0*.json\0";
            dialog.lpstrFile = filename.data();
            dialog.nMaxFile = static_cast<DWORD>(filename.size());
            dialog.lpstrInitialDir = "scenes";
            dialog.lpstrDefExt = "json";
            // the working directory (data/) stays: meshes and textures load from it
            dialog.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
            const auto picked = save ? GetSaveFileNameA(&dialog) : GetOpenFileNameA(&dialog);
            if (!picked)
            {
                return std::nullopt;
            }
            return std::filesystem::path{filename.data()};
        }

        // The direction as azimuth (about y, 0 towards +z) and elevation in degrees, and back
        std::array<float, 2> azimuthElevation(const Vector3& direction)
        {
            const auto length = std::sqrt(
                direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]
            );
            if (!(length > Zero<Float>()))
            {
                return {0.f, 90.f};
            }
            return {
                static_cast<float>(std::atan2(direction[0], direction[2])) * Degrees,
                static_cast<float>(std::asin(std::clamp(direction[1] / length, -One<Float>(), One<Float>()))) * Degrees
            };
        }

        Vector3 directionOf(const std::array<float, 2>& angles)
        {
            const auto azimuth = angles[0] / Degrees;
            const auto elevation = angles[1] / Degrees;
            return {
                static_cast<Float>(std::cos(elevation) * std::sin(azimuth)), static_cast<Float>(std::sin(elevation)),
                static_cast<Float>(std::cos(elevation) * std::cos(azimuth))
            };
        }
    }

    SceneExplorer::SceneExplorer(const HWND ownerIn) : owner(ownerIn)
    {
    }

    bool SceneExplorer::draw(SceneSession& session, bool& open)
    {
        auto changed = false;
        ImGui::SetNextWindowPos(ImVec2(340.f, 10.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(400.f, 640.f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Scene (F5)", &open))
        {
            const auto& model = session.model();
            ImGui::TextUnformatted(model.name.empty() ? "(unnamed scene)" : model.name.c_str());
            tooltip(model.description);
            if (session.isDirty())
            {
                ImGui::SameLine();
                ImGui::TextDisabled("(edited)");
            }
            ImGui::TextDisabled(
                "%s", session.hasFile() ? session.file().generic_string().c_str() : "built in code (Save As writes a file)"
            );
            changed |= drawFileButtons(session);
            if (!session.lastError().empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
                ImGui::TextWrapped("%s", session.lastError().c_str());
                ImGui::PopStyleColor();
            }

            ImGui::Separator();
            ImGui::BeginChild("tree", ImVec2(0.f, ImGui::GetContentRegionAvail().y * 0.45f), ImGuiChildFlags_Border | ImGuiChildFlags_ResizeY);
            changed |= drawEnvironment(session);
            drawLightList(session);
            drawObjectList(session);
            ImGui::EndChild();

            ImGui::BeginChild("properties");
            const auto& selection = session.selection;
            if (selection.kind == SelectionKind::Light && selection.index < session.model().lights.size())
            {
                changed |= drawLight(session, selection.index);
            }
            else if (selection.kind == SelectionKind::Object && selection.index < session.model().objects.size())
            {
                drawObject(session, selection.index);
            }
            else
            {
                ImGui::TextDisabled("Select a light or an object");
            }
            ImGui::EndChild();
        }
        ImGui::End();
        return changed;
    }

    bool SceneExplorer::drawFileButtons(SceneSession& session) const
    {
        auto changed = false;
        if (ImGui::Button("Open..."))
        {
            if (const auto file = pickSceneFile(owner, false, ""))
            {
                changed |= session.openFile(*file);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(session.isDirty() ? "Reload (discard edits)" : "Reload"))
        {
            changed |= session.reload();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!session.hasFile());
        if (ImGui::Button("Save"))
        {
            session.save();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Save As..."))
        {
            const auto start = session.hasFile() ? session.file().filename().string() : session.model().name + ".json";
            if (const auto file = pickSceneFile(owner, true, start))
            {
                session.saveAs(*file);
            }
        }
        return changed;
    }

    bool SceneExplorer::drawEnvironment(SceneSession& session) const
    {
        auto changed = false;
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (!ImGui::TreeNode("Environment"))
        {
            return false;
        }
        auto& model = session.edit();

        ImGui::SeparatorText("Ambient light");
        tooltip(
            "Light from everywhere: the stand-in for the light other surfaces reflect where no diffuse rays gather it "
            "(Whitted ray tracing, and the further bounces at the hits of diffuse rays). It lights a white surface to its "
            "brightness."
        );
        auto ambientChanged = colorPicker("Ambient colour", model.ambient.color, true);
        ambientChanged |= dragBrightness("Ambient brightness", model.ambient.brightness);

        ImGui::SeparatorText("Background");
        auto backgroundChanged = false;
        if (model.background.kind == BackgroundKind::Color)
        {
            backgroundChanged = colorPicker("Background colour", model.background.color, false);
        }
        else
        {
            ImGui::Text("Environment image %s", model.background.texture.c_str());
        }

        if (ambientChanged || backgroundChanged)
        {
            session.commit();
            changed = true;
        }
        ImGui::TreePop();
        return changed;
    }

    void SceneExplorer::drawLightList(SceneSession& session)
    {
        const auto& lights = session.model().lights;
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (!ImGui::TreeNode("lights", "Lights (%zu)", lights.size()))
        {
            return;
        }
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(lights.size()));
        while (clipper.Step())
        {
            for (auto row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            {
                const auto index = static_cast<ASizeT>(row);
                const SceneSelection item{SelectionKind::Light, index};
                ImGui::PushID(row);
                swatch(lights[index].color, true);
                if (ImGui::Selectable(lightLabel(lights[index], index).c_str(), session.selection == item))
                {
                    session.selection = item;
                }
                tooltip(lights[index].description);
                ImGui::PopID();
            }
        }
        ImGui::TreePop();
    }

    void SceneExplorer::drawObjectList(SceneSession& session)
    {
        const auto& objects = session.model().objects;
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (!ImGui::TreeNode("objects", "Objects (%zu)", objects.size()))
        {
            return;
        }
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(objects.size()));
        while (clipper.Step())
        {
            for (auto row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            {
                const auto index = static_cast<ASizeT>(row);
                const SceneSelection item{SelectionKind::Object, index};
                ImGui::PushID(row);
                if (ImGui::Selectable(objectLabel(objects[index], index).c_str(), session.selection == item))
                {
                    session.selection = item;
                }
                tooltip(objects[index].description);
                ImGui::PopID();
            }
        }
        ImGui::TreePop();
    }

    bool SceneExplorer::drawLight(SceneSession& session, const ASizeT index)
    {
        auto& light = session.edit().lights[index];
        auto changed = false;
        ImGui::PushID("light");

        auto name = light.name;
        if (ImGui::InputText("Name", &name, ImGuiInputTextFlags_EnterReturnsTrue))
        {
            light.name = name;
            changed = true;
        }
        tooltip("Enter renames the light");
        if (!light.description.empty())
        {
            ImGui::TextWrapped("%s", light.description.c_str());
        }

        auto type = static_cast<int>(light.type);
        if (ImGui::Combo("Type", &type, LightTypeNames.data(), static_cast<int>(LightTypeNames.size())))
        {
            const auto previous = light.type;
            light.type = static_cast<LightType>(type);
            // a directional light from where the light was, a light in its place from the direction it came from
            if (light.type == LightType::Directional && previous != LightType::Directional)
            {
                light.direction = light.position;
            }
            changed = true;
        }

        if (light.type == LightType::Directional)
        {
            auto angles = azimuthElevation(light.direction);
            if (ImGui::SliderFloat2("Azimuth, elevation", angles.data(), -180.f, 180.f, "%.1f deg"))
            {
                angles[1] = std::clamp(angles[1], -90.f, 90.f);
                light.direction = directionOf(angles);
                changed = true;
            }
            tooltip("Where the light comes from: the azimuth about the vertical axis (0 from the front, +z), the "
                "elevation above the horizon");
            changed |= dragFloat("Angular radius", light.angularRadius, 0.02f, 0.f, 20.f, "%.2f deg");
            tooltip("The sun's is 0.27 degrees; 0 gives hard shadows");
        }
        else
        {
            changed |= dragFloat3("Position", light.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f");
        }

        changed |= colorPicker("Colour", light.color, true);
        changed |= dragBrightness("Brightness", light.brightness);
        tooltip(
            light.type == LightType::Directional
                ? "How bright it lights a white surface facing it"
                : "How bright it lights a white surface facing it at the distance 1 (falling off with the square of the "
                  "distance). Sphere and box lights keep the light they give when resized: only their shadows soften "
                  "and their glow dims"
        );

        if (light.type == LightType::Sphere)
        {
            changed |= dragFloat("Radius", light.radius, 0.002f, 0.001f, FLT_MAX, "%.3f");
        }
        if (light.type == LightType::Box)
        {
            changed |= dragFloat3("Size", light.size, 0.005f, 0.f, FLT_MAX, "%.3f");
            changed |= dragFloat3("Rotation", light.rotation, 0.5f, -360.f, 360.f, "%.1f deg");
            ImGui::TextUnformatted("Glowing faces");
            for (auto face = Zero<ASizeT>(); face < FaceLabels.size(); ++face)
            {
                ImGui::SameLine();
                const auto bit = 1u << face;
                auto glows = (light.emittingFaces & bit) != 0u;
                if (ImGui::Checkbox(FaceLabels[face], &glows))
                {
                    light.emittingFaces = glows ? light.emittingFaces | bit : light.emittingFaces & ~bit;
                    changed = true;
                }
            }
        }

        ImGui::Spacing();
        ImGui::TextDisabled(
            light.type == LightType::Directional ? "Directional lights don't move in Light mode"
                                                 : "Light mode (3): right-drag moves it along z"
        );
        ImGui::PopID();

        if (changed)
        {
            session.commit();
        }
        return changed;
    }

    void SceneExplorer::drawObject(const SceneSession& session, const ASizeT index)
    {
        const auto& object = session.model().objects[index];
        const auto infos = session.objectInfos();
        const auto* info = index < infos.size() ? &infos[index] : nullptr;

        ImGui::Text("%s", object.name.c_str());
        if (!object.description.empty())
        {
            ImGui::TextWrapped("%s", object.description.c_str());
        }
        if (info && !info->compiled)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
            ImGui::TextWrapped("Not in the scene: its mesh wasn't found (see the log)");
            ImGui::PopStyleColor();
        }

        ImGui::SeparatorText("Form");
        ImGui::Text("%s", formName(object.form).c_str());
        if (info && info->compiled)
        {
            ImGui::Text("%zu faces", static_cast<size_t>(info->faces));
            if (info->infinite)
            {
                ImGui::TextUnformatted("infinite");
            }
            else
            {
                ImGui::Text("bounds %s", vector(info->boundsMin).c_str());
                ImGui::Text("    to %s", vector(info->boundsMax).c_str());
            }
        }

        ImGui::SeparatorText("Placement");
        const auto& placement = object.placement;
        ImGui::Text("scale        %s", vector(placement.scale).c_str());
        ImGui::Text("rotation     %s deg", vector(placement.rotation).c_str());
        ImGui::Text("translation  %s%s", vector(placement.translation).c_str(),
                    placement.anchor == Anchor::Bottom ? " (its bottom)" : "");

        ImGui::SeparatorText("Material");
        const auto& material = object.material;
        constexpr std::array TypeNames{"matte", "plastic", "metal", "dielectric", "emissive"};
        ImGui::Text("%s", TypeNames[static_cast<ASizeT>(material.type)]);
        if (material.type != MaterialType::Dielectric)
        {
            swatch(material.color, false);
            ImGui::Text("colour %s", colorName(material.color).c_str());
        }
        if (material.type == MaterialType::Plastic)
        {
            ImGui::Text("specular F0 %g", material.specular);
        }
        if (material.type == MaterialType::Plastic || material.type == MaterialType::Metal
            || material.type == MaterialType::Dielectric)
        {
            ImGui::Text("roughness %g", material.roughness);
        }
        if (material.type == MaterialType::Dielectric || material.ior != One<Float>())
        {
            ImGui::Text("index of refraction %g", material.ior);
        }
        if (material.type == MaterialType::Dielectric)
        {
            ImGui::Text("absorption lengths %s", vector(material.absorption).c_str());
        }
        constexpr std::array ChannelNames{"diffusion", "reflectance", "specular", "roughness", "transmittance", "emittance"};
        for (auto channel = Zero<ASizeT>(); channel < MaterialChannelCount; ++channel)
        {
            if (const auto& overridden = material.channels[channel])
            {
                ImGui::TextWrapped("%s: %s", ChannelNames[channel], channelText(*overridden).c_str());
            }
        }

        if (object.textureTransform != TextureTransformModel{})
        {
            const auto& transform = object.textureTransform;
            ImGui::SeparatorText("Texture transform");
            ImGui::Text("scale %g, %g  rotation %g deg  translation %g, %g", transform.scale[0], transform.scale[1],
                        transform.rotation, transform.translation[0], transform.translation[1]);
        }

        ImGui::Spacing();
        ImGui::TextDisabled("Object mode (2): right-drag moves it along z, left-drag scales it");
    }
}
