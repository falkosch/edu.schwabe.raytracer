#include "SceneExplorer.h"
#include "stdafx.h"

#include "color_picker.h"
#include "form_name.h"
#include "property_row.h"

#include <commdlg.h>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <scenemodel/celsius.h>
#include <scenemodel/device_compilation.h>
#include <scenemodel/substance_properties.h>
#include <string>
#include <system_error>
#include <utility>

namespace raytracerui
{
    using namespace scenemodel;
    using raytracer::sky::CloudKind;

    namespace
    {
        // Whether the mouse drags a control: more edits like the one just made follow
        [[nodiscard]] bool isDragging()
        {
            return ImGui::IsAnyItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
        }

        template <typename Enum>
        using Option = std::pair<Enum, const char*>;

        constexpr std::array<Option<LightType>, 9> LightTypes{
            {{LightType::Point, "Point"}, {LightType::Sphere, "Sphere"}, {LightType::Box, "Box"},
             {LightType::Directional, "Directional"}, {LightType::Spot, "Spot"}, {LightType::Disc, "Disc"},
             {LightType::Tube, "Tube"}, {LightType::Form, "Form"}, {LightType::Photometric, "Photometric"}}
        };
        constexpr std::array<Option<PhotometricOpeningKind>, 5> OpeningKinds{
            {{PhotometricOpeningKind::Point, "None (a point)"}, {PhotometricOpeningKind::Profile, "The profile's"},
             {PhotometricOpeningKind::Rectangle, "Rectangle"}, {PhotometricOpeningKind::Ellipse, "Ellipse"},
             {PhotometricOpeningKind::Ellipsoid, "Ellipsoid"}}
        };
        constexpr std::array<Option<SpotOutlineShape>, 2> SpotShapes{
            {{SpotOutlineShape::Disc, "Disc"}, {SpotOutlineShape::Rectangle, "Rectangle"}}
        };
        constexpr std::array<Option<GoboPlane>, 2> GoboPlanes{{{GoboPlane::Gate, "Gate"}, {GoboPlane::Shutter, "Shutter"}}};
        constexpr std::array<Option<LightTextureMode>, 2> LightTextureModes{
            {{LightTextureMode::Distribute, "Distribute"}, {LightTextureMode::Filter, "Filter"}}
        };
        constexpr std::array<Option<SpotFilter>, 2> SpotFilters{
            {{SpotFilter::Passthrough, "Passthrough"}, {SpotFilter::Honeycomb, "Honeycomb"}}
        };
        constexpr std::array<Option<ClearingShape>, 4> ClearingShapes{
            {{ClearingShape::Rectangle, "Rectangle"}, {ClearingShape::Disc, "Disc"},
             {ClearingShape::Outline, "Outline"}, {ClearingShape::Objects, "Objects"}}
        };
        // Without the scene's objects: a CSG form's operand, a light, a fog
        constexpr std::array PlainClearingShapes{ClearingShapes[0], ClearingShapes[1], ClearingShapes[2]};

        constexpr std::array<Option<CutShape>, 2> CutShapes{
            {{CutShape::Solid, "Solid"}, {CutShape::Objects, "Around objects"}}
        };
        constexpr std::array<Option<FormKind>, 27> FormKinds{
            {{FormKind::Sphere, "Sphere"}, {FormKind::Box, "Box"}, {FormKind::Plane, "Plane"}, {FormKind::Disc, "Disc"},
             {FormKind::Cylinder, "Cylinder"}, {FormKind::Cone, "Cone"}, {FormKind::Capsule, "Capsule"},
             {FormKind::RoundCone, "Round cone"}, {FormKind::RoundBox, "Round box"},
             {FormKind::RoundedCylinder, "Rounded cylinder"}, {FormKind::Torus, "Torus"},
             {FormKind::CappedTorus, "Capped torus"}, {FormKind::Link, "Link"}, {FormKind::Pyramid, "Pyramid"},
             {FormKind::Wedge, "Wedge"}, {FormKind::TriangularPrism, "Triangular prism"},
             {FormKind::HexagonalPrism, "Hexagonal prism"}, {FormKind::Octahedron, "Octahedron"},
             {FormKind::QuarticSphere, "Quartic sphere"}, {FormKind::Goursat, "Goursat"}, {FormKind::Lathe, "Lathe"},
             {FormKind::TubePath, "Tube path"}, {FormKind::CSG, "CSG"}, {FormKind::CSGLayer, "CSG layer"},
             {FormKind::Landscape, "Landscape"}, {FormKind::Tree, "Tree"}, {FormKind::Mesh, "Mesh"}}
        };
        // The form kinds but those left out
        template <ASizeT Count>
        constexpr auto FormKindsWithout(const std::array<FormKind, Count>& leftOut)
        {
            std::array<Option<FormKind>, FormKinds.size() - Count> kinds{};
            auto count = ASizeT{0};
            for (const auto& kind : FormKinds)
            {
                if (std::ranges::find(leftOut, kind.first) == leftOut.end())
                {
                    kinds[count++] = kind;
                }
            }
            return kinds;
        }
        // A light's forms: all but the plane
        constexpr auto LightFormKinds = FormKindsWithout(std::array{FormKind::Plane});
        // A CSG form's operands: the solids, not the disc and the tree (a mesh only where it is closed)
        constexpr auto OperandFormKinds = FormKindsWithout(std::array{FormKind::Disc, FormKind::Tree});
        // A CSG layer's: the finite solids, not the plane either
        constexpr auto LayerOperandFormKinds =
            FormKindsWithout(std::array{FormKind::Plane, FormKind::Disc, FormKind::Tree});
        // A plant's on a landscape: the finite ones
        constexpr auto PlantFormKinds = FormKindsWithout(std::array{FormKind::Plane, FormKind::Landscape});
        constexpr std::array<Option<TreePreset>, 6> TreePresets{
            {{TreePreset::Broadleaf, "Broadleaf"}, {TreePreset::Conifer, "Conifer"}, {TreePreset::Birch, "Birch"},
             {TreePreset::Bush, "Bush"}, {TreePreset::Fern, "Fern"}, {TreePreset::Grass, "Grass"}}
        };
        constexpr std::array<Option<raytracer::CrownShape>, 8> CrownShapes{
            {{raytracer::CrownShape::Cone, "Cone"}, {raytracer::CrownShape::Sphere, "Sphere"},
             {raytracer::CrownShape::Hemisphere, "Hemisphere"}, {raytracer::CrownShape::Cylinder, "Cylinder"},
             {raytracer::CrownShape::TaperedCylinder, "Tapered cylinder"}, {raytracer::CrownShape::Flame, "Flame"},
             {raytracer::CrownShape::InverseCone, "Inverse cone"},
             {raytracer::CrownShape::BluntFlame, "Blunt flame"}}
        };
        constexpr std::array<Option<raytracer::BranchArrangement>, 2> BranchArrangements{
            {{raytracer::BranchArrangement::Around, "Around"}, {raytracer::BranchArrangement::Flat, "To two sides"}}
        };
        constexpr std::array<Option<raytracer::LeafShape>, 3> LeafShapes{
            {{raytracer::LeafShape::Oval, "Oval"}, {raytracer::LeafShape::Lobed, "Lobed"},
             {raytracer::LeafShape::Needle, "Needle"}}
        };
        constexpr std::array<Option<raytracer::CSGOperation>, 3> CSGOperations{
            {{raytracer::CSGOperation::Union, "Union"}, {raytracer::CSGOperation::Intersection, "Intersection"},
             {raytracer::CSGOperation::Difference, "Difference"}}
        };
        constexpr std::array<Option<BoxTextureMapping>, 2> BoxMappings{
            {{BoxTextureMapping::PerFace, "Per face"}, {BoxTextureMapping::Spherical, "Spherical"}}
        };
        constexpr std::array<Option<Anchor>, 2> Anchors{
            {{Anchor::Center, "Its center"}, {Anchor::Bottom, "Its bottom"}}
        };
        // Where a landscape lies in the scene
        constexpr std::array<Option<Anchor>, 3> GroundAnchors{
            {Anchors[0], Anchors[1], {Anchor::Ground, "Its bottom, on the ground"}}
        };
        // A tree stands by its foot either way
        constexpr std::array<Option<Anchor>, 2> TreeAnchors{
            {{Anchor::Center, "Its foot"}, {Anchor::Ground, "Its foot, on the ground"}}
        };
        constexpr std::array<Option<MaterialType>, 7> MaterialTypes{
            {{MaterialType::Matte, "Matte"}, {MaterialType::Plastic, "Plastic"}, {MaterialType::Metal, "Metal"},
             {MaterialType::Dielectric, "Dielectric"}, {MaterialType::Subsurface, "Subsurface"},
             {MaterialType::Emissive, "Emissive"}, {MaterialType::Translucent, "Translucent"}}
        };
        constexpr std::array<Option<std::optional<raytracer::spectral::Metal>>, 6> Metals{
            {{std::nullopt, "By its colour"}, {raytracer::spectral::Metal::Al, "Aluminium"},
             {raytracer::spectral::Metal::Cu, "Copper"}, {raytracer::spectral::Metal::Au, "Gold"},
             {raytracer::spectral::Metal::Fe, "Iron"}, {raytracer::spectral::Metal::Ag, "Silver"}}
        };
        constexpr std::array<Option<Substance>, 28> Substances{
            {{Substance::Plaster, "Plaster, painted"}, {Substance::Concrete, "Concrete"}, {Substance::Stone, "Stone"},
             {Substance::Marble, "Marble"}, {Substance::Brick, "Brick"}, {Substance::Asphalt, "Asphalt"},
             {Substance::Soil, "Soil"}, {Substance::Sand, "Sand, dry"}, {Substance::Ceramic, "Ceramic"},
             {Substance::Glass, "Glass"}, {Substance::Wood, "Wood"}, {Substance::Paper, "Paper"},
             {Substance::Textile, "Textile"}, {Substance::Foam, "Foam"}, {Substance::Plastic, "Plastic"},
             {Substance::Rubber, "Rubber"}, {Substance::Skin, "Skin"}, {Substance::Leaf, "Leaf"},
             {Substance::Water, "Water"}, {Substance::Ice, "Ice"}, {Substance::Snow, "Snow"},
             {Substance::Steel, "Steel"}, {Substance::StainlessSteel, "Stainless steel"},
             {Substance::Aluminium, "Aluminium"}, {Substance::Copper, "Copper"}, {Substance::Brass, "Brass"},
             {Substance::Silver, "Silver"}, {Substance::Gold, "Gold"}}
        };
        // How a dielectric disperses: not at all, by an Abbe number around its index, or as a named glass
        enum class DispersionChoice { None, AbbeNumber, BK7, F2, SF11, Water, Diamond };
        constexpr std::array<Option<DispersionChoice>, 7> DispersionChoices{
            {{DispersionChoice::None, "None"}, {DispersionChoice::AbbeNumber, "By its Abbe number"},
             {DispersionChoice::BK7, "Crown glass N-BK7"}, {DispersionChoice::F2, "Flint glass F2"},
             {DispersionChoice::SF11, "Dense flint SF11"}, {DispersionChoice::Water, "Water"},
             {DispersionChoice::Diamond, "Diamond"}}
        };

        [[nodiscard]] DispersionChoice dispersionChoice(const MaterialModel& material) noexcept
        {
            if (material.glass)
            {
                return static_cast<DispersionChoice>(
                    static_cast<int>(DispersionChoice::BK7) + static_cast<int>(*material.glass)
                );
            }
            return material.abbeNumber > Zero<Float>() ? DispersionChoice::AbbeNumber : DispersionChoice::None;
        }

        // The float next to an open bound of a domain, stepped further in where rounding leaves it outside: a drag's
        // bound
        template <typename Inside>
        [[nodiscard]] float insideBound(const float bound, const float towards, const Inside& inside)
        {
            auto value = std::nextafter(bound, towards);
            for (auto step = 0; step < 64 && !inside(value); ++step)
            {
                value = std::nextafter(value, towards);
            }
            return value;
        }

        // Whether Cauchy's law of the Abbe number keeps every visible index of a dielectric of the ior above 0
        [[nodiscard]] bool cauchyKeepsIndicesPositive(const Float abbeNumber, const Float ior) noexcept
        {
            return raytracer::spectral::Dispersion::abbe(abbeNumber).keepsIndicesPositive(ior);
        }

        // The least Abbe number the ior allows (Dispersion::leastAbbeNumber: below it an index of the visible range
        // falls to 0 or less, and the rays in the glass multiply without end), as a drag's bound
        [[nodiscard]] float leastAbbeNumber(const Float ior)
        {
            return insideBound(
                std::max(static_cast<float>(raytracer::spectral::Dispersion::leastAbbeNumber(ior)), FLT_MIN), FLT_MAX,
                [&](const float abbeNumber) { return cauchyKeepsIndicesPositive(static_cast<Float>(abbeNumber), ior); }
            );
        }

        constexpr std::array<Option<ScatteringMethod>, 2> ScatteringMethods{
            {{ScatteringMethod::Profile, "Profile"}, {ScatteringMethod::RandomWalk, "Random walk"}}
        };
        constexpr std::array<Option<ChannelKind>, 8> ChannelKinds{
            {{ChannelKind::Constant, "Constant"}, {ChannelKind::Texture, "Texture"}, {ChannelKind::Noise, "Noise"},
             {ChannelKind::SolidNoise, "Solid noise"}, {ChannelKind::Waves, "Water waves"},
             {ChannelKind::Normals, "Surface normals"}, {ChannelKind::Product, "Product"},
             {ChannelKind::Layers, "Layers by place"}}
        };
        constexpr std::array<Option<raytracer::NoiseShape>, 2> NoiseShapes{
            {{raytracer::NoiseShape::Smooth, "Smooth"}, {raytracer::NoiseShape::Ridged, "Ridged"}}
        };
        constexpr std::array<Option<NoiseKind>, 2> NoiseKinds{
            {{NoiseKind::Perlin, "Perlin"}, {NoiseKind::Simplex, "Simplex"}}
        };
        constexpr std::array<Option<TextureWrap>, 3> TextureWraps{
            {{TextureWrap::Repeat, "Repeat"}, {TextureWrap::ClampV, "Clamp at the poles"},
             {TextureWrap::Clamp, "Clamp"}}
        };
        constexpr std::array<Option<raytracer::ImageChannel>, 4> ImageChannels{
            {{raytracer::ImageChannel::All, "Colour"}, {raytracer::ImageChannel::Red, "Red"},
             {raytracer::ImageChannel::Green, "Green"}, {raytracer::ImageChannel::Blue, "Blue"}}
        };
        constexpr std::array<Option<EnvironmentProjection>, 5> Projections{
            {{EnvironmentProjection::FisheyeDome, "Fisheye dome"}, {EnvironmentProjection::MirrorBall, "Mirror ball"},
             {EnvironmentProjection::AngularMap, "Angular map"},
             {EnvironmentProjection::LatitudeLongitude, "Latitude-longitude"},
             {EnvironmentProjection::AllSkyFisheye, "All-sky fisheye"}}
        };
        constexpr std::array<Option<BackgroundKind>, 3> BackgroundKinds{
            {{BackgroundKind::Color, "Colour"}, {BackgroundKind::Environment, "Environment image"},
             {BackgroundKind::Sky, "Sky"}}
        };
        constexpr std::array<Option<OrbitCenter>, 2> OrbitCenters{
            {{OrbitCenter::Planet, "The scene's planet"}, {OrbitCenter::Sun, "The sun"}}
        };
        constexpr std::array<Option<raytracer::sky::SurfaceKind>, 2> SurfaceKinds{
            {{raytracer::sky::SurfaceKind::Rock, "Rock"}, {raytracer::sky::SurfaceKind::Gas, "Gas"}}
        };
        constexpr std::array<Option<CloudKind>, 5> CloudKinds{
            {{CloudKind::Cumulus, "Cumulus"}, {CloudKind::Stratocumulus, "Stratocumulus"},
             {CloudKind::Altocumulus, "Altocumulus"}, {CloudKind::Cirrus, "Cirrus"},
             {CloudKind::Cumulonimbus, "Cumulonimbus"}}
        };
        constexpr std::array<Option<raytracer::FogShape>, 4> FogShapes{
            {{raytracer::FogShape::Everywhere, "Everywhere"}, {raytracer::FogShape::Box, "Box"},
             {raytracer::FogShape::Ellipsoid, "Ellipsoid"}, {raytracer::FogShape::Form, "Form"}}
        };
        constexpr std::array<Option<Sensor>, 9> Sensors{
            {{Sensor::Observer, "Human eye"}, {Sensor::Silicon, "Silicon camera, no infrared cut"},
             {Sensor::Infrared, "Infrared filter, 720 nm"}, {Sensor::ColorInfrared, "Colour infrared camera"},
             {Sensor::ColorInfraredFilm, "Colour infrared film"},
             {Sensor::MultialkaliIntensifier, "Night vision, generation 2"},
             {Sensor::GalliumArsenideIntensifier, "Night vision, generation 3"},
             {Sensor::Ultraviolet, "Ultraviolet camera"}, {Sensor::Thermal, "Thermal camera"}}
        };
        static_assert(Sensors.size() == SensorNames.size());
        using raytracer::color::Palette;
        constexpr std::array<Option<std::optional<Palette>>, 7> PaletteChoices{
            {{std::nullopt, "The device's"}, {Palette::WhiteHot, "White is most"}, {Palette::BlackHot, "Black is most"},
             {Palette::GreenPhosphor, "Green phosphor P43"}, {Palette::WhitePhosphor, "White phosphor P45"},
             {Palette::Iron, "Iron"}, {Palette::Rainbow, "Rainbow"}}
        };
        constexpr std::array ChannelNames{
            "Diffusion", "Reflectance", "Specular", "Roughness", "Transmittance", "Emittance", "Subsurface",
            "Translucency", "Film", "Metalness", "Bump"
        };
        constexpr std::array FaceLabels{"-x", "+x", "-y", "+y", "-z", "+z"};
        constexpr float Degrees = 180.f / 3.14159265f;

        // Just above absolute zero
        // The least span of a palette, in degrees
        constexpr auto LeastDegrees = 0.1f;

        constexpr auto Thousand = static_cast<Float>(1000);

        constexpr auto LeastCelsius = static_cast<float>(AbsoluteZero) + 0.01f;

        // The smallest scale the panel sets: a scale of 0 has no inverse
        constexpr auto MinScale = static_cast<Float>(1e-3);

        // The smallest radius and side of a form the panel sets
        constexpr auto MinProportion = static_cast<Float>(1e-2);

        // The upper end of a proportion without one
        constexpr auto NoMaximum = static_cast<Float>(FLT_MAX);

        // The labels' column fits the longest label this many levels deep (an object's material: Objects, the object,
        // Material); its border widens it for deeper rows
        constexpr float LabelDepth = 3.f;

        constexpr ImVec4 ErrorColor{1.f, 0.4f, 0.4f, 1.f};

        template <typename Enum, ASizeT Count>
        [[nodiscard]] const char* nameOf(const std::array<Option<Enum>, Count>& options, const Enum value) noexcept
        {
            const auto found = std::ranges::find(options, value, &Option<Enum>::first);
            return found != options.end() ? found->second : "?";
        }

        // A property row and its widget, which takes "##value" as its label (in the row's own id scope); the help is
        // the tooltip of both
        template <typename Widget>
        bool row(const char* label, const std::string& help, Widget&& widget)
        {
            ImGui::PushID(label);
            propertyRow(label, help);
            const bool changed = widget();
            tooltip(help);
            ImGui::PopID();
            return changed;
        }

        // A note in the values' column, wrapped at its width
        void noteRow(const std::string& text, const ImVec4* color = nullptr)
        {
            propertyRow("");
            ImGui::PushStyleColor(ImGuiCol_Text, color ? *color : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", text.c_str());
            ImGui::PopStyleColor();
        }

        // A combo of the options, as wide as the longest; true where another one was picked
        template <typename Enum, ASizeT Count>
        bool choiceRow(const char* label, Enum& value, const std::array<Option<Enum>, Count>& options,
                       const std::string& help = {})
        {
            return row(label, help, [&]
            {
                std::array<const char*, Count> names{};
                std::ranges::transform(options, names.begin(), &Option<Enum>::second);
                ImGui::SetNextItemWidth(comboWidth(names));
                auto changed = false;
                if (ImGui::BeginCombo("##value", nameOf(options, value)))
                {
                    for (const auto& [option, name] : options)
                    {
                        const auto selected = option == value;
                        if (ImGui::Selectable(name, selected) && !selected)
                        {
                            value = option;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                return changed;
            });
        }

        // A combo of file names (of data/meshes, data/textures); a name that isn't among them shows as it is
        // With optional, the list starts with "(none)", which clears the name
        bool fileRow(const char* label, std::string& value, const std::vector<std::string>& names,
                     const std::string& help = {}, const bool optional = false)
        {
            return row(label, help, [&]
            {
                ImGui::SetNextItemWidth(comboWidth(names));
                auto changed = false;
                if (ImGui::BeginCombo("##value", value.empty() ? "(none)" : value.c_str()))
                {
                    if (optional && ImGui::Selectable("(none)", value.empty()) && !value.empty())
                    {
                        value.clear();
                        changed = true;
                    }
                    for (const auto& name : names)
                    {
                        if (const auto selected = name == value; ImGui::Selectable(name.c_str(), selected) && !selected)
                        {
                            value = name;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                return changed;
            });
        }

        // A row's bounds are its value's domain: a typed value (Ctrl + click) stays within them too, as the reader of
        // scene files refuses what lies beyond (a scene saved with a typed brightness of -1 didn't open again). Values
        // without bounds take -FLT_MAX and FLT_MAX, or 0 and 0.
        // flags: ImGuiSliderFlags_AlwaysClamp where the bounds are 0 and 0 and mean that
        constexpr ImGuiSliderFlags TypedWithinBounds = ImGuiSliderFlags_ClampOnInput;

        bool dragRow(const char* label, Float& value, const float speed, const float minimum, const float maximum,
                     const char* format, const std::string& help = {},
                     const ImGuiSliderFlags flags = TypedWithinBounds)
        {
            return row(label, help, [&]
            {
                auto shown = static_cast<float>(value);
                if (!ImGui::DragFloat("##value", &shown, speed, minimum, maximum, format, flags))
                {
                    return false;
                }
                value = static_cast<Float>(shown);
                return true;
            });
        }

        bool dragRow(const char* label, Float2& values, const float speed, const float minimum, const float maximum,
                     const char* format, const std::string& help = {},
                     const ImGuiSliderFlags flags = TypedWithinBounds)
        {
            return row(label, help, [&]
            {
                std::array shown{static_cast<float>(x(values)), static_cast<float>(y(values))};
                if (!ImGui::DragFloat2("##value", shown.data(), speed, minimum, maximum, format, flags))
                {
                    return false;
                }
                values = Float2(static_cast<Float>(shown[0]), static_cast<Float>(shown[1]));
                return true;
            });
        }

        bool dragRow(const char* label, Float3& values, const float speed, const float minimum, const float maximum,
                     const char* format, const std::string& help = {},
                     const ImGuiSliderFlags flags = TypedWithinBounds)
        {
            return row(label, help, [&]
            {
                std::array shown{static_cast<float>(x(values)), static_cast<float>(y(values)),
                                 static_cast<float>(z(values))};
                if (!ImGui::DragFloat3("##value", shown.data(), speed, minimum, maximum, format, flags))
                {
                    return false;
                }
                values = Float3(
                    static_cast<Float>(shown[0]), static_cast<Float>(shown[1]), static_cast<Float>(shown[2])
                );
                return true;
            });
        }

        // A value that may be given or not (without: what it is then); start: as it begins when it is given
        bool optionalRow(const char* label, std::optional<Float>& value, const Float start, const std::string& without,
                         const float speed, const float minimum, const char* const format, const std::string& help)
        {
            return row(label, help, [&]
            {
                auto given = value.has_value();
                auto edited = ImGui::Checkbox("##given", &given);
                if (edited)
                {
                    value = given ? std::optional{start} : std::nullopt;
                }
                ImGui::SameLine();
                if (!value)
                {
                    ImGui::TextDisabled("%s", without.c_str());
                    return edited;
                }
                ImGui::SetNextItemWidth(-FLT_MIN);
                auto shown = static_cast<float>(*value);
                if (ImGui::DragFloat("##value", &shown, speed, minimum, FLT_MAX, format, ImGuiSliderFlags_AlwaysClamp))
                {
                    value = static_cast<Float>(shown);
                    edited = true;
                }
                return edited;
            });
        }

        // (a slider spans its value's whole domain: typed values stay within it, as a drag row's)
        bool sliderRow(const char* label, Float& value, const float minimum, const float maximum, const char* format,
                       const std::string& help = {}, const ImGuiSliderFlags flags = ImGuiSliderFlags_AlwaysClamp)
        {
            return row(label, help, [&]
            {
                auto shown = static_cast<float>(value);
                if (!ImGui::SliderFloat("##value", &shown, minimum, maximum, format, flags))
                {
                    return false;
                }
                value = static_cast<Float>(shown);
                return true;
            });
        }

        // A seed of what is generated, with a button that takes another one
        bool seedRow(const char* label, int& seed, const std::string& help)
        {
            constexpr auto MaxSeed = 1 << 30;
            return row(label, help, [&]
            {
                const auto& style = ImGui::GetStyle();
                constexpr auto* Another = "Another";
                const auto button = ImGui::CalcTextSize(Another).x + 2.f * style.FramePadding.x;
                ImGui::SetNextItemWidth(
                    std::max(ImGui::GetContentRegionAvail().x - button - style.ItemInnerSpacing.x, 1.f)
                );
                auto changed = ImGui::InputInt("##value", &seed);
                ImGui::SameLine(0.f, style.ItemInnerSpacing.x);
                if (ImGui::Button(Another))
                {
                    seed = static_cast<int>(shading::deriveSeed(static_cast<UInt_32>(seed), 0) % MaxSeed);
                    changed = true;
                }
                seed = std::clamp(seed, 0, MaxSeed);
                return changed;
            });
        }

        // Where a layer of a channel lies: the rows of what doesn't limit it hide
        bool layerPlaceRows(LayerPlaceModel& place)
        {
            constexpr auto Clamped = ImGuiSliderFlags_AlwaysClamp;
            constexpr auto Ceiling = static_cast<Float>(180);
            const auto speed = [](const std::optional<Float>& height)
            {
                return std::max(0.005f, std::abs(static_cast<float>(height.value_or(Zero<Float>()))) * 0.005f);
            };
            auto changed = optionalRow("From the height", place.lowest, Zero<Float>(), "any", speed(place.lowest),
                                       -FLT_MAX, "%.3f", "The scene's y from which it lies, in scene units");
            changed |= optionalRow("Up to the height", place.highest, place.lowest.value_or(One<Float>()), "any",
                                   speed(place.highest), -FLT_MAX, "%.3f",
                                   "The scene's y up to which it lies, in scene units");
            if (place.lowest || place.highest)
            {
                changed |= dragRow("Height's blend", place.heightBlend, 0.005f, 0.f, FLT_MAX, "%.3f",
                                   "Over how much height it sets in and ends, half of it to each side of the limit "
                                   "(scene units; 0: at once)", Clamped);
            }
            changed |= dragRow("From the slope", place.flattest, 0.25f, 0.f, 180.f, "%.1f deg",
                               "The flattest slope that it lies on: 0 level ground, 90 a wall, 180 a ceiling, by the "
                               "surface with its bumps", Clamped);
            changed |= dragRow("Up to the slope", place.steepest, 0.25f, 0.f, 180.f, "%.1f deg",
                               "The steepest slope that it lies on: snow about 50, scree 35, soil and grass 40",
                               Clamped);
            if (place.flattest > Zero<Float>() || place.steepest < Ceiling)
            {
                changed |= dragRow("Slope's blend", place.slopeBlend, 0.25f, 0.f, 180.f, "%.1f deg",
                                   "Over how many degrees it sets in and ends, half of it to each side of the limit",
                                   Clamped);
            }
            if (sliderRow("Cover", place.cover, 0.f, 1.f, "%.3f",
                          "The share of the surface within these limits that it covers"))
            {
                place.cover = std::clamp(place.cover, Zero<Float>(), One<Float>());
                changed = true;
            }
            changed |= dragRow("Patch size", place.patchSize,
                               std::max(0.002f, static_cast<float>(place.patchSize) * 0.01f), 0.f, FLT_MAX, "%.3f",
                               "About how large the patches are in which it covers its share, in scene units (0: no "
                               "patches, an even mixture). Where a limit blends, they get smaller", Clamped);
            if (place.patched())
            {
                if (sliderRow("Patches' softness", place.patchSoftness, 0.f, 1.f, "%.3f",
                              "How far the patches' edges blend: 0 sharp"))
                {
                    place.patchSoftness = std::clamp(place.patchSoftness, Zero<Float>(), One<Float>());
                    changed = true;
                }
                changed |= seedRow("Seed", place.seed, "Other patches");
            }
            return changed;
        }

        // A noise that fills an object's space
        bool solidNoiseRows(SolidNoiseModel& noise)
        {
            const auto smallest = static_cast<float>(min3(convert<Float4>(noise.size, Zero<Float>())));
            auto changed = false;
            if (dragRow("Size", noise.size, std::max(1e-5f, smallest * 0.01f), FLT_MIN, FLT_MAX, "%.4g",
                        "How large its largest features are along the object's axes, in scene units: a longer one "
                        "makes grooves along that axis, as bark has them"))
            {
                noise.size = max(noise.size, Float3(static_cast<Float>(FLT_MIN)));
                changed = true;
            }
            changed |= choiceRow("Shape", noise.shape, NoiseShapes,
                                 "Smooth: rounded hills and hollows. Ridged: sharp crests between hollows");
            changed |= row("Octaves", "How many sizes of features lie on each other, each half as large as the last",
                           [&] { return ImGui::SliderInt("##value", &noise.octaves, 1, SolidNoiseModel::MaxOctaves,
                                                         "%d", ImGuiSliderFlags_AlwaysClamp); });
            if (noise.octaves > 1)
            {
                if (sliderRow("Detail", noise.detail, 0.f, 1.f, "%.3f",
                              "How strong each size of features is as a share of the larger one before: bumps at 0.5 "
                              "are as rough up close as from afar, more is gritty"))
                {
                    noise.detail = std::clamp(noise.detail, Zero<Float>(), One<Float>());
                    changed = true;
                }
            }
            changed |= seedRow("Seed", noise.seed, "Another pattern of the noise");
            changed |= optionalRow(
                "Along branches", noise.tubeRadius, static_cast<Float>(0.15), "along the axes",
                std::max(1e-6f, static_cast<float>(noise.tubeRadius.value_or(One<Float>())) * 0.01f), FLT_MIN,
                "as thick as %.4g",
                "Winds the noise around a tree's trunk and branches by their texture coordinates, its size's second "
                "number along them, so that grooves follow every branch. The sizes hold on a branch of this radius, in "
                "scene units; thinner ones have as many grooves around them, finer and flatter"
            );
            return changed;
        }

        // The waves that a wind raises on water
        bool wavesRows(WavesModel& waves)
        {
            constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
            auto changed = dragRow("Wind (m/s)", waves.wind, 0.02f, 0.f, FLT_MAX, "%.2f",
                                   "10 m above the water: 1 a breath, 5 a breeze, 10 a fresh wind, 17 a gale; 0: none, "
                                   "the water is still. From 4 m/s on the waves of wide water break with foam",
                                   AlwaysClamp);
            if (!(waves.wind > Zero<Float>()))
            {
                return changed;
            }
            changed |= dragRow("Wind from (deg)", waves.direction, 0.2f, -FLT_MAX, FLT_MAX, "%.1f",
                               "From -z (north) over +x (east): 270 from the west");
            changed |= optionalRow(
                "Over water for", waves.fetch, static_cast<Float>(1000), "as far as it reaches",
                std::max(1e-3f, static_cast<float>(waves.fetch.value_or(One<Float>())) * 0.01f), FLT_MIN, "%.4g m",
                "How far the wind has blown over the water: waves grow on the way, so a pond's stay small. Without a "
                "tick a plane is the open sea, and a pool's or a pond's water as wide as its form"
            );
            changed |= dragRow("Time (s)", waves.time, 0.02f, -FLT_MAX, FLT_MAX, "%.2f",
                               "The waves run on, the long ones faster");
            changed |= seedRow("Seed", waves.seed, "Other waves of the same kind");
            return changed;
        }

        // The illuminance that the scene's white stands for: given, or by its background
        bool whiteIlluminanceRow(HeatModel& heat, const BackgroundModel& background, const std::string& help)
        {
            auto without = heat;
            without.whiteIlluminance.reset();
            const auto white = SceneCompiler::whiteIlluminance(without, background);
            return optionalRow(
                "White at", heat.whiteIlluminance, white, std::format("{:.6g} lux", white),
                std::max(1e-6f, static_cast<float>(heat.whiteIlluminance.value_or(white)) * 0.01f), 0.f, "%.6g lux",
                help
            );
        }

        // What the device around an image intensifier or a thermal camera adds to its image
        bool deviceRows(CameraModel& camera)
        {
            constexpr auto Clamped = ImGuiSliderFlags_AlwaysClamp;
            auto given = camera.device.has_value();
            auto changed = row(
                "Device's look",
                "The image as the device shows it, with its noise and its resolution, an intensifier's halos around "
                "bright lights too; else as its sensor alone would see it",
                [&] { return ImGui::Checkbox("##value", &given); }
            );
            if (changed)
            {
                camera.device = given ? std::optional(DeviceModel{}) : std::nullopt;
            }
            if (!camera.device)
            {
                return changed;
            }
            auto& device = *camera.device;
            if (!isIntensifier(camera.sensor))
            {
                changed |= dragRow("Pixels", device.pixels, 1.f, 1.f, FLT_MAX, "%.0f",
                                   "The detector's along the image's longer side: 160 to 640 as a rule", Clamped);
                changed |= dragRow("Noise", device.noise, 0.5f, 0.f, FLT_MAX, "%.0f mK",
                                   "The temperature difference at 30 deg C that is as large as the noise, in "
                                   "thousandths of a degree: 30 to 100 without cooling, 20 with it. Colder things have "
                                   "more noise", Clamped);
                return changed;
            }
            changed |= dragRow("Signal to noise", device.signalToNoise, 0.05f, 0.01f, FLT_MAX, "%.1f",
                               "Of a spot of 0.2 mm on the tube under 108 microlux, as data sheets have it: 12 for an "
                               "old tube, 25 to 35 for a new one. Its square counts the photons the tube sees",
                               Clamped);
            changed |= dragRow("Exposure time", device.exposureTime,
                               std::max(1e-5f, static_cast<float>(device.exposureTime) * 0.01f), 1e-6f, FLT_MAX,
                               "%.3g s", "The longer, the less it flickers: the eye sums up about a tenth of a second",
                               Clamped);
            changed |= dragRow("Resolution", device.resolution, 0.1f, 0.1f, FLT_MAX, "%.0f lp/mm",
                               "The finest lines that show, in pairs of a bright and a dark one per millimetre of the "
                               "tube's 17.5: 45 to 72", Clamped);
            changed |= dragRow("Halo", device.haloDiameter, 0.005f, 0.f, FLT_MAX, "%.2f mm",
                               "The diameter of the disc of light around a bright light, whatever its distance, on the "
                               "tube's 17.5 mm: four times the gap behind its photocathode, whose electrons bounce off "
                               "the channel plate", Clamped);
            changed |= row("Round image", "The tube's own, as wide as the image is high, black around it",
                           [&] { return ImGui::Checkbox("##value", &device.roundWindow); });
            return changed;
        }

        // A temperature that may be given or not, in degrees Celsius
        bool temperatureRow(const char* label, std::optional<Float>& celsius, const Float start,
                            const std::string& without, const std::string& help)
        {
            return optionalRow(label, celsius, start, without, 0.1f, LeastCelsius, "%.1f deg C", help);
        }

        // What a material is made of, given or its type's
        bool substanceRow(MaterialModel& material)
        {
            return row("Substance",
                       "What it is made of, which takes up heat, keeps it and lets it spread: stone in the evening "
                       "still has the noon's sun, a metal sheet evens its heat out. With its emissivity where none is "
                       "given. By its type: plaster what is matte, skin what scatters, metals themselves",
                       [&]
                       {
                           const auto byType = std::string(nameOf(Substances, [&]
                           {
                               auto typed = material;
                               typed.heat.substance.reset();
                               return typed.substance();
                           }())) + " (the type's)";
                           const auto* const shown =
                               material.heat.substance ? nameOf(Substances, *material.heat.substance) : byType.c_str();
                           ImGui::SetNextItemWidth(-FLT_MIN);
                           if (!ImGui::BeginCombo("##value", shown))
                           {
                               return false;
                           }
                           auto edited = false;
                           if (ImGui::Selectable(byType.c_str(), !material.heat.substance) && material.heat.substance)
                           {
                               material.heat.substance.reset();
                               edited = true;
                           }
                           for (const auto& [substance, name] : Substances)
                           {
                               const auto selected = material.heat.substance == substance;
                               if (ImGui::Selectable(name, selected) && !selected)
                               {
                                   material.heat.substance = substance;
                                   edited = true;
                               }
                           }
                           ImGui::EndCombo();
                           return edited;
                       });
        }

        // What a lamp or a glowing surface gives per watt
        bool efficacyRow(std::optional<Float>& efficacy, const Color& color)
        {
            const auto lamps = lampEfficacy(color);
            const auto speed = std::max(0.001f, static_cast<float>(efficacy.value_or(lamps)) * 0.01f);
            return optionalRow(
                "Efficacy", efficacy, std::max(lamps, static_cast<Float>(0.01)),
                std::format("{:.3g} lm/W (its colour's lamp)", lamps), speed, 0.001f, "%.3g lm/W",
                "The light it gives per watt. What doesn't leave it as light warms it, or leaves a blackbody's as "
                "infrared, which warms what it falls on: a candle 0.3, a light bulb 15, a fluorescent tube 70, an "
                "LED 100"
            );
        }

        // A brightness: the drag speed follows the value, so small and large values both tune finely
        bool brightnessRow(const char* label, Float& brightness, const std::string& help = {})
        {
            const auto speed = std::max(0.0005f, static_cast<float>(brightness) * 0.01f);
            return dragRow(label, brightness, speed, 0.f, FLT_MAX, "%.4g", help);
        }

        // A size above 0 of any magnitude: the drag speed follows the value
        bool sizeRow(const char* label, Float& size, const char* format, const std::string& help = {})
        {
            const auto speed = std::max(FLT_MIN, static_cast<float>(size) * 0.005f);
            if (!dragRow(label, size, speed, FLT_MIN, FLT_MAX, format, help))
            {
                return false;
            }
            size = std::max(size, static_cast<Float>(FLT_MIN));
            return true;
        }

        // A name: Enter takes it (a renamed object rebuilds the scene, so typing doesn't)
        bool nameRow(std::string& name, const std::string& help)
        {
            return row("Name", help, [&]
            {
                auto edited = name;
                if (!ImGui::InputText("##value", &edited, ImGuiInputTextFlags_EnterReturnsTrue) || edited == name)
                {
                    return false;
                }
                name = edited;
                return true;
            });
        }

        // Notes, saved with the scene: wrapped at the column's width, the box as high as they are (up to eight lines,
        // then they scroll). The image doesn't show them, so typing marks the scene edited without rendering it.
        void notesRow(SceneSession& session, std::string& notes, const std::string& help)
        {
            row("Notes", help, [&]
            {
                const auto& style = ImGui::GetStyle();
                const auto lineHeight = ImGui::GetTextLineHeight();
                const auto wrapWidth = ImGui::GetContentRegionAvail().x - 2.f * style.FramePadding.x;
                const auto textHeight = std::clamp(ImGui::CalcTextSize(notes.c_str(), nullptr, false, wrapWidth).y,
                                                   lineHeight, 8.f * lineHeight);
                if (const ImVec2 size{-FLT_MIN, textHeight + 2.f * style.FramePadding.y};
                    ImGui::InputTextMultiline("##value", &notes, size, ImGuiInputTextFlags_WordWrap))
                {
                    session.markEdited();
                }
                return false;
            });
        }

        // A tree node of its own row with a summary in the values' column, the row as high as a property's; true where
        // open (its children follow, then TreePop)
        [[nodiscard]] bool groupNode(const char* label, const std::string& summary, const ImGuiTreeNodeFlags flags = 0)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            const auto open = ImGui::TreeNodeEx(label, flags | ImGuiTreeNodeFlags_SpanAllColumns);
            if (!summary.empty())
            {
                ImGui::TableSetColumnIndex(1);
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("%s", summary.c_str());
            }
            return open;
        }

        // The nodes of a list's entries, each with a button that removes it: titleOf and summaryOf an entry's by its
        // index, rowsOf its rows (true where they changed it)
        template <typename Entry>
        bool entryNodes(std::vector<Entry>& entries, const std::function<std::string(ASizeT)>& titleOf,
                        const std::function<std::string(ASizeT)>& summaryOf, const std::function<bool(ASizeT)>& rowsOf)
        {
            auto changed = false;
            std::optional<ASizeT> removed;
            for (auto index = Zero<ASizeT>(); index < entries.size(); ++index)
            {
                ImGui::PushID(static_cast<int>(index));
                if (groupNode((titleOf(index) + "###entry").c_str(), summaryOf(index)))
                {
                    changed |= rowsOf(index);
                    propertyRow("");
                    if (ImGui::Button("Remove"))
                    {
                        removed = index;
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (removed)
            {
                entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
            }
            return changed;
        }

        // The id of a light's or object's node in its list
        [[nodiscard]] const void* nodeId(const ASizeT index) noexcept
        {
            return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(index));
        }

        // Draws the list's items: the runs of closed ones through a clipper (only the rows in view, so the Procedural
        // scene's 629 lights and 10000 objects stay fast), the open ones in full
        template <typename IsOpen, typename Draw>
        void drawItems(const ASizeT count, IsOpen&& isOpen, Draw&& draw)
        {
            auto start = Zero<ASizeT>();
            while (start < count)
            {
                auto end = start;
                while (end < count && !isOpen(end))
                {
                    ++end;
                }
                if (end > start)
                {
                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(end - start));
                    while (clipper.Step())
                    {
                        for (auto row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            draw(start + static_cast<ASizeT>(row));
                        }
                    }
                }
                if (end < count)
                {
                    draw(end);
                }
                start = end + One<ASizeT>();
            }
        }

        // The name, else the preferred one where it is listed, else the first one listed
        [[nodiscard]] std::string listedName(const std::vector<std::string>& names, const std::string_view preferred)
        {
            if (std::ranges::find(names, preferred) != names.end())
            {
                return std::string{preferred};
            }
            return names.empty() ? std::string{preferred} : names.front();
        }

        [[nodiscard]] std::string vector(const Float3& values)
        {
            return std::format("{:g}, {:g}, {:g}", x(values), y(values), z(values));
        }

        // Three decimals each, for the bounds
        [[nodiscard]] std::string rounded(const Float3& values)
        {
            return std::format("{:.3f}, {:.3f}, {:.3f}", x(values), y(values), z(values));
        }

        [[nodiscard]] std::string colorName(const Color& color)
        {
            switch (color.space)
            {
            case ColorSpace::SRGB: return "sRGB " + vector(color.values);
            case ColorSpace::LinearSRGB: return "linear sRGB " + vector(color.values);
            case ColorSpace::XYZ: return "XYZ " + vector(color.values);
            case ColorSpace::XyY: return "xyY " + vector(color.values);
            case ColorSpace::HSV: return "HSV " + vector(color.values);
            case ColorSpace::Blackbody: return std::format("blackbody {:g} K", x(color.values));
            case ColorSpace::D65: return "illuminant D65";
            case ColorSpace::IlluminantA: return "illuminant A";
            case ColorSpace::Lamp: return lampLabel(color.lamp);
            case ColorSpace::NarrowBand:
                return y(color.values) > Zero<Float>()
                    ? std::format("band {:g} nm, {:g} nm wide", x(color.values), y(color.values))
                    : std::format("line {:g} nm", x(color.values));
            case ColorSpace::Spectrum:
            case ColorSpace::Emission:
            {
                const auto* kind = color.space == ColorSpace::Emission ? "emission" : "spectrum";
                return color.spectrum && !color.spectrum->file.empty() ? std::format("{} {}", kind, color.spectrum->file)
                                                                       : std::format("measured {}", kind);
            }
            }
            return {};
        }

        // A day of the year as a date of a common year ("6 April"; 366 is December 31 of a leap year), or as its number
        // where the year isn't as long as the Earth's
        [[nodiscard]] std::string dateName(const Float day, const Float year)
        {
            if (std::abs(year - OrbitModel::earths().period) >= One<Float>())
            {
                return std::format("day {:.0f}", std::floor(day));
            }
            static constexpr std::array<std::pair<const char*, int>, 12> Months{{
                {"January", 31}, {"February", 28}, {"March", 31}, {"April", 30}, {"May", 31}, {"June", 30},
                {"July", 31}, {"August", 31}, {"September", 30}, {"October", 31}, {"November", 30},
                {"December", 31},
            }};
            auto remaining = std::clamp(static_cast<int>(std::floor(day)), 1, 365);
            for (const auto& [name, days] : Months)
            {
                if (remaining <= days)
                {
                    return std::format("{} {}", remaining, name);
                }
                remaining -= days;
            }
            return "31 December";
        }

        // Hours as a clock's time ("09:45")
        [[nodiscard]] std::string clockTime(const Float hours)
        {
            const auto minutes = static_cast<int>(std::lround(static_cast<double>(hours) * 60.0));
            return std::format("{:02}:{:02}", minutes / 60, minutes % 60);
        }

        // Where a sun, a moon or a planet stands ("32.1 deg high, 203.4 deg from north")
        [[nodiscard]] std::string placeText(const CelestialPlace& place)
        {
            return place.elevation >= Zero<Float>()
                       ? std::format("{:.1f} deg high, {:.1f} deg from north", place.elevation, place.azimuth)
                       : std::format("{:.1f} deg below the horizon", -place.elevation);
        }

        // How wide its disc looks, and how far away it is
        [[nodiscard]] std::string sizeText(const CelestialPlace& place)
        {
            return std::format("{:.3g} deg, {:.6g} km away", Two<Float>() * place.angularRadius, place.distance);
        }

        // How much of a moon's or a planet's disc the first sun lights, and how much the planet's shadow takes
        [[nodiscard]] std::string phaseText(const CelestialBodyPlace& place)
        {
            constexpr auto Percent = static_cast<Float>(100);
            const auto lit = std::format("{:.0f} % lit", Percent * place.lit);
            return place.inShadow > Zero<Float>()
                       ? std::format("{}, {:.0f} % in the planet's shadow", lit, Percent * place.inShadow)
                       : lit;
        }

        // Whether a place and a time turn anything of a sky, and its brightness shows
        [[nodiscard]] bool showsAnything(const BackgroundModel& sky) noexcept
        {
            return sky.air || sky.stars || sky.sun.brightness > Zero<Float>() || !sky.suns.empty()
                || !sky.bodies.empty();
        }

        [[nodiscard]] bool isGrey(const Color& color) noexcept
        {
            return color.space == ColorSpace::LinearSRGB && allTrue(color.values == xxx(color.values));
        }

        [[nodiscard]] std::string channelText(const ChannelModel& channel)
        {
            switch (channel.kind)
            {
            case ChannelKind::Constant:
                return isGrey(channel.color) ? std::format("{:g}", x(channel.color.values)) : colorName(channel.color);
            case ChannelKind::Texture:
                return "texture " + channel.texture
                    + (channel.imageChannel == raytracer::ImageChannel::Red ? ", red"
                           : channel.imageChannel == raytracer::ImageChannel::Green ? ", green"
                           : channel.imageChannel == raytracer::ImageChannel::Blue ? ", blue" : "")
                    + (channel.linear ? " (linear)" : "")
                    + (channel.wrap == TextureWrap::ClampV ? ", clamped at the poles"
                           : channel.wrap == TextureWrap::Clamp ? ", clamped" : "");
            case ChannelKind::Noise:
                return std::format(
                    "{} noise, {} octave{}", channel.noise == NoiseKind::Perlin ? "Perlin" : "Simplex", channel.octaves,
                    channel.octaves == 1 ? "" : "s"
                );
            case ChannelKind::SolidNoise:
                return std::format(
                    "{} solid noise, {} octave{}",
                    channel.solidNoise.shape == raytracer::NoiseShape::Ridged ? "ridged" : "smooth",
                    channel.solidNoise.octaves, channel.solidNoise.octaves == 1 ? "" : "s"
                );
            case ChannelKind::Waves:
                return channel.waves.wind > Zero<Float>()
                           ? std::format("waves by {:.3g} m/s of wind", static_cast<double>(channel.waves.wind))
                           : std::string("still water");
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
            case ChannelKind::Layers:
                return std::format("{} layer{}", channel.layers.size(), channel.layers.size() == 1 ? "" : "s");
            }
            return {};
        }

        // A scene file picked in the file dialog, or none
        [[nodiscard]] std::optional<std::filesystem::path>
        pickSceneFile(HWND owner, const bool save, const std::string& start)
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
            if (const auto picked = save ? GetSaveFileNameA(&dialog) : GetOpenFileNameA(&dialog); !picked)
            {
                return std::nullopt;
            }
            return std::filesystem::path{filename.data()};
        }

        // The direction as azimuth (about y, 0 towards +z) and elevation in degrees, and back
        [[nodiscard]] std::array<float, 2> azimuthElevation(const Float3& direction) noexcept
        {
            const auto distance = length(direction);
            if (!(distance > Zero<Float>()))
            {
                return {0.f, 90.f};
            }
            return {
                static_cast<float>(std::atan2(x(direction), z(direction))) * Degrees,
                static_cast<float>(std::asin(std::clamp(y(direction) / distance, -One<Float>(), One<Float>())))
                    * Degrees
            };
        }

        Float3 directionOf(const std::array<float, 2>& angles) noexcept
        {
            const auto azimuth = angles[0] / Degrees;
            const auto elevation = angles[1] / Degrees;
            return Float3(
                static_cast<Float>(std::cos(elevation) * std::sin(azimuth)), static_cast<Float>(std::sin(elevation)),
                static_cast<Float>(std::cos(elevation) * std::cos(azimuth))
            );
        }

        // A new light of the type at the place: a softbox facing down for a box light, a directional light from
        // above the camera, anchored at the place
        [[nodiscard]] LightModel newLight(const LightType type, const Float3& place, const CameraModel& camera)
        {
            LightModel light;
            light.type = type;
            light.position = place;
            switch (type)
            {
            case LightType::Point: light.name = "point light";
                break;
            case LightType::Sphere: light.name = "sphere light";
                break;
            case LightType::Box:
                light.name = "softbox";
                light.size = Float3(Half<Float>(), static_cast<Float>(0.02), Half<Float>());
                light.emittingFaces = LightModel::faceBit(1, false);
                break;
            case LightType::Directional:
                {
                    // shown at the place
                    light.name = "directional light";
                    const auto back = camera.position - camera.lookAt;
                    light.direction = back + OneY<Float3>() * lengthv(back);
                    light.anchor = place;
                    break;
                }
            case LightType::Spot:
                // above the place, aimed down at it
                light.name = "spot light";
                light.position = place + OneY<Float3>();
                light.target = place;
                break;
            case LightType::Disc:
                // a ceiling disc above the place, glowing down
                light.name = "disc light";
                light.position = place + OneY<Float3>();
                light.rotation = Float3(static_cast<Float>(180), Zero<Float>(), Zero<Float>());
                light.radius = static_cast<Float>(0.15);
                break;
            case LightType::Photometric:
                // above the place, aimed down at it
                light.name = "photometric light";
                light.position = place + OneY<Float3>();
                light.target = place;
                light.profile = "downlight";
                break;
            case LightType::Tube:
                // a tube lying above the place
                light.name = "tube light";
                light.position = place + OneY<Float3>() * Half<Float3>();
                light.rotation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(90));
                light.radius = static_cast<Float>(0.02);
                light.length = static_cast<Float>(0.6);
                break;
            case LightType::Form:
                // a ring lamp above the place
                light.name = "form light";
                light.position = place + OneY<Float3>() * Half<Float3>();
                light.form.tubeRadius = static_cast<Float>(0.1);
                light.scale = Float3(static_cast<Float>(0.3));
                break;
            }
            return light;
        }

        // Makes a light of the previous type a form light of the same shape; one without a shape gets a small one
        void takeForm(LightModel& light, const LightType previous)
        {
            switch (previous)
            {
            case LightType::Sphere:
                light.form = FormModel::of(FormKind::Sphere);
                light.scale = Float3(light.radius);
                break;
            case LightType::Box:
                light.form = FormModel::of(FormKind::Box);
                light.scale = max(light.size * Half<Float3>(), Float3(MinScale));
                break;
            case LightType::Disc:
                light.form = FormModel::of(FormKind::Disc);
                light.scale = Float3(light.radius);
                break;
            case LightType::Tube:
                light.form = FormModel::of(FormKind::Cylinder);
                light.scale =
                    max(Float3(light.radius, light.length * Half<Float>(), light.radius), Float3(MinScale));
                break;
            default:
                light.scale = allTrue(light.scale == One<Float3>()) ? Float3(static_cast<Float>(0.1)) : light.scale;
                break;
            }
        }

        [[nodiscard]] Float radians(const Float angle) noexcept
        {
            return angle * Pi<Float>() / static_cast<Float>(180);
        }

        // What a profile's file tells of its luminous opening
        [[nodiscard]] std::string openingNote(const raytracer::PhotometricOpening& opening)
        {
            using raytracer::PhotometricOutline;
            if (opening.outline == PhotometricOutline::None || !(opening.length > Zero<Float>())
                || !(opening.width > Zero<Float>()))
            {
                return "Its file gives no opening across its axis: a point";
            }
            using raytracer::PhotometricSolidKind;
            if (opening.solid == PhotometricSolidKind::Ellipsoid)
            {
                return opening.length == opening.width && opening.length == opening.height
                           ? std::format("Its file's: a sphere {:.3g} m across", opening.length)
                           : std::format("Its file's: a spheroid of {:.3g} x {:.3g} m, {:.3g} m along the axis",
                                         opening.length, opening.width, opening.height);
            }
            if (opening.solid == PhotometricSolidKind::CylinderAlongLength
                || opening.solid == PhotometricSolidKind::CylinderAlongWidth)
            {
                const auto alongLength = opening.solid == PhotometricSolidKind::CylinderAlongLength;
                return std::format("Its file's: a lying cylinder {:.3g} m long, {:.3g} x {:.3g} m across",
                                   alongLength ? opening.length : opening.width,
                                   alongLength ? opening.width : opening.length, opening.height);
            }
            const auto sides = opening.height > Zero<Float>()
                                   ? std::format(", {:.3g} m along the axis (its sides glow too)", opening.height)
                                   : std::string{};
            if (opening.outline == PhotometricOutline::Rectangle)
            {
                return std::format("Its file's: a rectangle of {:.3g} x {:.3g} m{}", opening.length, opening.width,
                                   sides);
            }
            return opening.length == opening.width
                       ? std::format("Its file's: a circle {:.3g} m across{}", opening.length, sides)
                       : std::format("Its file's: an ellipse of {:.3g} x {:.3g} m{}", opening.length, opening.width,
                                     sides);
        }

        // A photometric light's opening: none, its profile's at a scale, or a rectangle or an ellipse of a size
        bool openingRows(LightModel& light, const std::shared_ptr<const raytracer::PhotometricProfile>& profile)
        {
            auto& opening = light.opening;
            auto changed = choiceRow(
                "Opening", opening.kind, OpeningKinds,
                "Its luminous opening: flat across its axis, or with a height a box, a cylinder or an ellipsoid "
                "around its position. Each point of it sends the profile's light: far away the light is the same, "
                "close to it softer and dimmer, and the opening shows. Without one it is a point"
            );
            if (changed && opening.kind == PhotometricOpeningKind::Ellipsoid && !(opening.height > Zero<Float>()))
            {
                // a sphere to start with
                opening.height = x(opening.size);
            }
            if (opening.kind == PhotometricOpeningKind::Profile)
            {
                // any scale and size above 0 (the least the compiler takes), typed ones too: a scene file takes no
                // others
                changed |= dragRow("Units per metre", opening.scale, 0.005f, 1e-6f, FLT_MAX, "%.4g",
                                   "The scene's units per metre: the file gives its opening in metres",
                                   ImGuiSliderFlags_AlwaysClamp);
                if (profile)
                {
                    noteRow(openingNote(profile->opening()));
                }
            }
            else if (opening.kind != PhotometricOpeningKind::Point)
            {
                changed |= dragRow("Opening size", opening.size, 0.002f, 1e-4f, FLT_MAX, "%.4f",
                                   "Along its side u (its profile's plane C = 0) and across it",
                                   ImGuiSliderFlags_AlwaysClamp);
                const auto ellipsoid = opening.kind == PhotometricOpeningKind::Ellipsoid;
                changed |= dragRow("Opening height", opening.height, 0.002f, ellipsoid ? 1e-4f : 0.f, FLT_MAX, "%.4f",
                                   ellipsoid ? "Its size along the axis"
                                             : "Along the axis, around the light's position: with one the sides glow "
                                               "too (a box, a cylinder); 0 for a flat opening",
                                   ImGuiSliderFlags_AlwaysClamp);
            }
            if (opening.kind != PhotometricOpeningKind::Point)
            {
                changed |= dragRow("Opening glow", opening.glow, 0.001f, 0.f, FLT_MAX, "%.4f",
                                   "The least the opening shows of its brightest direction's radiance, where its "
                                   "profile sends less: a diffuser that still glows from the side. What is seen of "
                                   "it, not the light it sends",
                                   ImGuiSliderFlags_AlwaysClamp);
            }
            return changed;
        }

        // A spot's emitter or shutter: its shape, then its radius or size
        bool spotOutlineRows(
            const char* shapeLabel, const char* radiusLabel, const char* sizeLabel, SpotOutlineModel& outline,
            const std::string& help, const std::string& radiusHelp
        )
        {
            auto changed = choiceRow(shapeLabel, outline.shape, SpotShapes, help);
            if (outline.shape == SpotOutlineShape::Disc)
            {
                changed |= dragRow(radiusLabel, outline.radius, 0.0005f, 0.f, FLT_MAX, "%.4f", radiusHelp);
            }
            else
            {
                changed |= dragRow(sizeLabel, outline.size, 0.001f, 0.f, FLT_MAX, "%.4f",
                                   "Along its sides u and v (0 along one for a point emitter)");
            }
            return changed;
        }

        // A spot's half size along its side u or v (a disc's radius along both)
        [[nodiscard]] Float spotHalfSize(const SpotOutlineModel& outline, const ASizeT side) noexcept
        {
            return outline.shape == SpotOutlineShape::Disc ? outline.radius : outline.size[side] * Half<Float>();
        }

        // The least share of its shutter's size that a lens shows in the far field for the beam and field angles to set
        // the shutter: focused farther away, only the emitter follows them
        constexpr auto MinShutterShare = static_cast<Float>(1e-3);

        // The full beam and field angles in degrees of a spot along one side from its emitter's and its shutter's half
        // sizes there: full light within the beam, none beyond the field (negative beams: no core in full light).
        // Through a lens the emitter's image is sharp at the focus, and the shutter's size its blur, shutterShare
        // (length / focus) of it in the far field: full light within the beam inside the blurred edge.
        [[nodiscard]] std::array<Float, 2> beamAndField(
            const Float emitterHalf, const Float shutterHalf, const Float length,
            const std::optional<Float> shutterShare
        ) noexcept
        {
            // both as the angles of the points (length, offset), at once
            const auto shutter = shutterHalf * shutterShare.value_or(One<Float>());
            const auto inner = shutterShare ? emitterHalf - shutter : shutter - emitterHalf;
            const auto offsets = Float4(inner, shutter + emitterHalf, Zero<Float>(), Zero<Float>());
            const auto angles =
                atan2(Float4(length), offsets) * Float4(Two<Float>() * static_cast<Float>(180) / Pi<Float>());
            return {x(angles), y(angles)};
        }

        // The half sizes of a spot's emitter and shutter (x, y) that give the beam and field angles: beamAndField's
        // inverse. A lens whose focus is so far that its shutter hardly shows keeps the shutter.
        Float4 halvesOf(
            const Float beam, const Float field, const Float shutterHalf, const Float length,
            const std::optional<Float> shutterShare
        ) noexcept
        {
            // the tangents of the half angles at once; the emitter's half size and the shutter's share are half their
            // difference and half their sum times the length, through a lens the other way around
            Float4 sines, cosines;
            sincos(Float4(beam, field, Zero<Float>(), Zero<Float>()) * Float4(radians(Half<Float>())), sines, cosines);
            const auto tangents = sines / cosines;
            const auto signs = shutterShare ? Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())
                                            : Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto halves = multiplyAdd(xxxx(tangents), signs, yyyy(tangents)) * Float4(length * Half<Float>());
            if (!shutterShare)
            {
                return halves;
            }
            if (*shutterShare < MinShutterShare)
            {
                const auto emitterHalf = y(tangents) * length - shutterHalf * *shutterShare;
                return Float4(std::max(emitterHalf, Zero<Float>()), shutterHalf, Zero<Float>(), Zero<Float>());
            }
            return halves / Float4(One<Float>(), *shutterShare, One<Float>(), One<Float>());
        }

        // Where the beam goes along the spot's sides with its tilt, its barn doors and its lens, for each side
        void spotSideNotes(const LightModel& light)
        {
            const auto spot = compileSpot(light);
            for (const auto& [side, name] : {std::pair{ASizeT{0}, 'u'}, std::pair{ASizeT{1}, 'v'}})
            {
                const auto angles = spotAngles(spot, side);
                if (!angles)
                {
                    noteRow(std::format("Along {}: no light", name));
                    continue;
                }
                const auto& ends = angles->even;
                const auto even = ends ? std::format("even light from {:.1f} to {:.1f} deg", x(*ends), y(*ends))
                                       : std::string{"no even light"};
                noteRow(std::format("Along {}: {}, none beyond {:.1f} and {:.1f} deg", name, even, x(angles->field),
                                    y(angles->field)));
            }
        }

        // The beam and field angles of a spot along its sides, editable where both outlines have one shape (a disc's
        // radius, a rectangle's sizes follow them at the length and the focus); notes tell where the light goes where
        // the outlines' shapes differ or the shutter's tilt or barn doors cut the beam
        bool spotAngleRows(LightModel& light)
        {
            auto& spot = light.spot;
            if (!(spot.length > Zero<Float>()))
            {
                noteRow("At the length 0 the shutter only clips the emitter: it lights its half space");
                return false;
            }
            const auto shutterShare =
                spot.focus ? std::optional(spot.length / std::max(*spot.focus, static_cast<Float>(1e-3)))
                           : std::nullopt;
            const auto help = std::string{
                spot.focus ? "The full angles far from the light: full light within the beam, none beyond the field; "
                             "in between the edge the lens leaves soft there. Editing them sets the emitter's and the "
                             "shutter's sizes at the length and the focus (only the emitter's for a distant focus)"
                           : "The full angles: all of the emitter shows within the beam, none of it beyond the field; "
                             "in between the soft edge. Editing them sets the emitter's and the shutter's sizes at the "
                             "length"
            } + " (for the shutter parallel to the emitter, without barn doors)";
            const auto edit = [&](const char* label, const ASizeT side)
            {
                return row(label, help, [&]
                {
                    const auto shutterHalf = spotHalfSize(spot.shutter, side);
                    const auto angles =
                        beamAndField(spotHalfSize(spot.emitter, side), shutterHalf, spot.length, shutterShare);
                    std::array shown{static_cast<float>(angles[0]), static_cast<float>(angles[1])};
                    if (!ImGui::DragFloat2("##value", shown.data(), 0.1f, -179.f, 179.f, "%.1f deg"))
                    {
                        return false;
                    }
                    // a lens's shutter sets the soft edge: one closes it
                    const auto field =
                        std::clamp(static_cast<Float>(shown[1]), static_cast<Float>(0.01), static_cast<Float>(179));
                    const auto beam = std::clamp(
                        static_cast<Float>(shown[0]), -field, shutterShare ? static_cast<Float>(0.999) * field : field
                    );
                    const auto halves = halvesOf(beam, field, shutterHalf, spot.length, shutterShare);
                    if (spot.emitter.shape == SpotOutlineShape::Disc)
                    {
                        spot.emitter.radius = x(halves);
                        spot.shutter.radius = y(halves);
                    }
                    else
                    {
                        spot.emitter.size[side] = Two<Float>() * x(halves);
                        spot.shutter.size[side] = Two<Float>() * y(halves);
                    }
                    return true;
                });
            };
            auto changed = false;
            const auto mixed = spot.emitter.shape != spot.shutter.shape;
            if (!mixed)
            {
                const auto disc = spot.emitter.shape == SpotOutlineShape::Disc;
                changed |= edit(disc ? "Beam, field" : "Beam, field (u)", 0);
                changed |= !disc && edit("Beam, field (v)", 1);
            }
            if (mixed || spot.barnDoors || anyTrue(spot.tilt != Zero<Float2>()))
            {
                spotSideNotes(light);
            }
            return changed;
        }

        // A spot's lens, barn doors and tilt
        bool spotOpticsRows(SpotModel& spot)
        {
            auto lens = spot.focus.has_value();
            auto changed = row("Lens",
                               "A lens in the shutter (a profile spot): it projects the emitter's outline sharp at its "
                               "focus, the shutter's size sets how soft the edge gets elsewhere",
                               [&] { return ImGui::Checkbox("##value", &lens); });
            if (changed)
            {
                spot.focus = lens ? std::optional(static_cast<Float>(3)) : std::nullopt;
            }
            if (spot.focus)
            {
                changed |= dragRow("Focus", *spot.focus, 0.01f, FLT_MIN, FLT_MAX, "%.3f",
                                   "Where the emitter's outline is sharp: its distance in front of the shutter, along "
                                   "the axis");
            }
            auto doors = spot.barnDoors.has_value();
            if (row("Barn doors",
                    "Flaps in front of the shutter: a rectangular opening that cuts the beam, the flaps running to it "
                    "from the shutter's bounding rectangle (shown with the housing)",
                    [&] { return ImGui::Checkbox("##value", &doors); }))
            {
                spot.barnDoors = doors ? std::optional(SpotBarnDoorsModel{}) : std::nullopt;
                changed = true;
            }
            if (spot.barnDoors)
            {
                changed |= dragRow("Opening", spot.barnDoors->size, 0.001f, 0.f, FLT_MAX, "%.4f",
                                   "Its full size along the shutter's sides u and v");
                changed |= dragRow("Distance", spot.barnDoors->distance, 0.001f, 0.f, FLT_MAX, "%.4f",
                                   "Of the opening in front of the shutter");
            }
            changed |= dragRow("Tilt (deg)", spot.tilt, 0.5f, -89.f, 89.f, "%.1f",
                               "The shutter turned against the emitter: about its side u, then about its side v (less "
                               "where it would reach behind the emitter). A lens turns with it, and the plane where "
                               "its image is sharp turns too: the three planes meet in one line");
            return changed;
        }

        // A light's gel
        bool gelRows(std::optional<Color>& gel)
        {
            auto hasGel = gel.has_value();
            auto changed = false;
            if (row("Gel", "A colour gel in front of the light: its colour is what it lets pass of each channel (its "
                           "luminance counts: it takes light away); the light's spectrum takes the gel's reflectance "
                           "spectrum",
                    [&] { return ImGui::Checkbox("##value", &hasGel); }))
            {
                gel = hasGel ? std::optional(
                                   Color::linearSRGB(One<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.05))
                               )
                             : std::nullopt;
                changed = true;
            }
            if (gel)
            {
                changed |= colorRows("Gel colour", *gel, false);
            }
            return changed;
        }

        // What an image does to a light's power
        bool lightTextureModeRow(LightTextureMode& mode)
        {
            return choiceRow("Image mode", mode, LightTextureModes,
                             "Distribute: the image spreads the light's power, its mean counts as 1 (a screen: as "
                             "bright whatever it shows). Filter: the image is a transmission, which takes light away "
                             "(a slide)");
        }

        // By how much a light's images are turned on its surface
        bool lightTextureRotationRow(Float& rotation, const bool tube)
        {
            return dragRow("Image rotation", rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                           tube ? "The image turned about the axis (shifted along its first coordinate)"
                                : "The images turned counterclockwise as seen from outside, about each face's "
                                  "middle (a quarter turn fits a rectangle's image to it again); what a turned "
                                  "image doesn't cover is black");
        }

        // A box, disc or tube light's honeycomb grid
        bool lightHoneycombRows(Float& honeycomb)
        {
            auto changed = false;
            auto grid = honeycomb > Zero<Float>();
            if (row("Honeycomb", "A grid in front of the glowing surface (a softbox's), which narrows the light by "
                                 "the direction; it only takes light away",
                    [&] { return ImGui::Checkbox("##value", &grid); }))
            {
                honeycomb = grid ? static_cast<Float>(30) : Zero<Float>();
                changed = true;
            }
            if (honeycomb > Zero<Float>())
            {
                changed |= dragRow("Cut-off angle", honeycomb, 0.1f, 0.1f, 89.9f, "%.1f deg",
                                   "From a face's normal, along the face's sides (on a tube's side along and "
                                   "around its axis): no light passes beyond it");
            }
            return changed;
        }

        // How the glow of a light's surface falls off towards its edge
        bool lightFalloffRow(Float& falloff)
        {
            if (!dragRow("Falloff", falloff, 0.02f, 0.f, FLT_MAX, "%.2f",
                         "How the glow falls off towards the surface's edge as seen, brighter at its middle as a light "
                         "bulb: the cosine of the angle to the surface's normal to this power. 0: an even glow. The "
                         "light's power stays the same"))
            {
                return false;
            }
            falloff = max(falloff, Zero<Float>());
            return true;
        }

        // A spot's gobo
        bool spotFilterRows(SpotModel& spot, const std::vector<std::string>& gobos)
        {
            auto changed = false;
            auto gobo = spot.gobo.has_value();
            if (row("Gobo", "A transmission texture (an image of data/gobos, whose colours colour the light) in the "
                            "gate or the shutter's plane, spanning that outline's bounding square",
                    [&] { return ImGui::Checkbox("##value", &gobo); }))
            {
                spot.gobo = gobo ? std::optional(SpotGoboModel{
                                       gobos.empty() ? std::string{} : gobos.front(), GoboPlane::Gate, Zero<Float>()
                                   })
                                 : std::nullopt;
                changed = true;
            }
            if (spot.gobo)
            {
                changed |= fileRow("Gobo image", spot.gobo->texture, gobos);
                changed |= choiceRow("Gobo plane", spot.gobo->plane, GoboPlanes,
                                     "In the gate over the emitter (a lens projects it sharp) or in the shutter's plane "
                                     "(a point emitter casts it as a sharp shadow)");
                changed |= dragRow("Gobo rotation", spot.gobo->rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                                   "About the spot's axis");
            }
            auto mirrored = spot.reflector.has_value();
            if (row("Reflector",
                    "A mirror lining the hull: the light reaches the opening also by bounces off its walls (the "
                    "first three as exact mirror images where the walls are flat, the others traced)",
                    [&] { return ImGui::Checkbox("##value", &mirrored); }))
            {
                spot.reflector = mirrored
                                     ? std::optional(Color::linearSRGB(
                                           static_cast<Float>(0.9), static_cast<Float>(0.9), static_cast<Float>(0.9)
                                       ))
                                     : std::nullopt;
                changed = true;
            }
            if (spot.reflector)
            {
                changed |= colorRows("Reflectance", *spot.reflector, false);
            }
            return changed;
        }

        // A spot light's target, roll and luminaire (its gobo as the scene has it, for the brightness on its axis)
        bool spotRows(
            LightModel& light, const std::vector<std::string>& gobos,
            const std::shared_ptr<const raytracer::SpotGobo>& gobo
        )
        {
            auto changed = dragRow("Target", light.target, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                                   "The point it aims at: it stays where it is when the light moves");
            auto& spot = light.spot;
            changed |= spotOutlineRows("Emitter", "Emitter radius", "Emitter size", spot.emitter,
                                       "Lambertian, facing the shutter", "0 for a point: a hard-edged cone");
            changed |= spotOutlineRows("Shutter", "Shutter radius", "Shutter size", spot.shutter,
                                       "The hull's only opening", "0 closes it");
            if (spot.emitter.shape == SpotOutlineShape::Rectangle || spot.shutter.shape == SpotOutlineShape::Rectangle)
            {
                changed |= dragRow("Roll (deg)", light.roll, 0.5f, -FLT_MAX, FLT_MAX, "%.1f",
                                   "About its axis: turns the rectangles' sides");
            }
            changed |= dragRow("Length", spot.length, 0.001f, 0.f, FLT_MAX, "%.3f",
                               "From the emitter to the shutter, inside the black hull");
            changed |= spotAngleRows(light);
            changed |= spotOpticsRows(spot);
            changed |= choiceRow("Filter", spot.filter, SpotFilters,
                                 "What the shutter does to the light: a honeycomb lets less of it pass the farther off "
                                 "the axis it leaves");
            if (spot.filter == SpotFilter::Honeycomb)
            {
                changed |= dragRow("Cut-off angle", spot.cutoffAngle, 0.1f, 0.1f, 89.9f, "%.1f deg",
                                   "From the axis: the honeycomb's cells let no light pass beyond it");
            }
            changed |= spotFilterRows(spot, gobos);
            changed |= row("Housing",
                           "Whether its black housing shows (from the emitter's outline to the shutter's, seen by the "
                           "camera and in mirrors, casting shadows of other lights) or only its glowing opening",
                           [&] { return ImGui::Checkbox("##value", &spot.housing); });
            noteRow(std::format("On its axis at the distance 1 from the shutter it lights a white surface to {:.4g}{}",
                                spotAxisBrightness(light, gobo),
                                spot.gobo && !gobo ? " (without the gobo, whose image doesn't load)" : ""));
            return changed;
        }

        // A new object of the form at the place: half a unit across, a floor through the place, a mesh fitted to half a
        // unit, a landscape below it
        [[nodiscard]] ObjectModel
        newObject(const FormKind kind, const Float3& place, const std::vector<std::string>& meshes)
        {
            ObjectModel object;
            object.form = FormModel::of(kind);
            object.placement.translation = place;
            switch (kind)
            {
            case FormKind::Plane: object.name = "floor";
                object.placement.rotation = Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>());
                break;
            case FormKind::Mesh:
                object.form.mesh = listedName(meshes, "teapot");
                object.form.fit = Half<Float>();
                object.name = object.form.mesh;
                break;
            case FormKind::Tree:
                {
                    // as high as it grows, its foot at the place
                    auto plant = treePreset(TreePreset::Broadleaf);
                    object.name = "tree";
                    object.form = std::move(plant.form);
                    object.material = std::move(plant.material);
                    object.meshMaterials = std::move(plant.meshMaterials);
                    break;
                }
            case FormKind::Landscape: object.name = "landscape";
                // its hills below the place
                object.placement.translation -= Float3(Zero<Float>(), object.form.landscape.height, Zero<Float>());
                break;
            default: object.name = formName(object.form);
                object.placement.scale = Float3(static_cast<Float>(0.25));
                break;
            }
            return object;
        }

        // A proportion of a form within its range: a slider where it has an upper end
        bool proportionRow(const char* label, Float& value, const Float minimum, const Float maximum,
                           const std::string& help)
        {
            const auto shownMinimum = static_cast<float>(minimum), shownMaximum = static_cast<float>(maximum);
            const auto changed = shownMaximum < FLT_MAX
                ? sliderRow(label, value, shownMinimum, shownMaximum, "%.3f", help, 0)
                : dragRow(label, value, 0.005f, shownMinimum, shownMaximum, "%.3f", help, 0);
            // (by the range itself, not by the rows' bounds as floats: in double precision those aren't its ends)
            value = changed ? std::clamp(value, minimum, maximum) : value;
            return changed;
        }

        // The rows of a material (SceneExplorer::drawMaterial), for an operand's own
        using MaterialRows = std::function<bool(MaterialModel&)>;

        template <ASizeT Count>
        bool operandRows(FormOperandModel& operand, const std::array<Option<FormKind>, Count>& kinds, const char* help,
                         const std::vector<std::string>& meshes, const MaterialRows& materialRows,
                         const MaterialModel& around);

        bool layerOperandListRows(const char* label, const char* each, const char* add,
                                  std::vector<FormOperandModel>& operands, const FormOperandModel& added,
                                  const std::vector<std::string>& meshes, const MaterialRows& materialRows,
                                  const MaterialModel& around);

        // The rows of a CSG layer's operand: its form, placement and grid
        bool layerOperandRows(
            FormOperandModel& operand, const std::vector<std::string>& meshes, const MaterialRows& materialRows,
            const MaterialModel& around
        );

        // "cylinder, 4 x 1 x 4"
        [[nodiscard]] std::string layerOperandSummary(const FormOperandModel& operand);

        // The rows of an operand's own material, starting from the one around it; none without materialRows
        bool ownMaterialRows(
            FormOperandModel& operand, const MaterialRows& materialRows, const MaterialModel& around, const char* help
        );

        // The rows of a mesh's file (of the names of data/meshes) and the size it is fitted to
        bool meshRows(FormModel& form, const std::vector<std::string>& meshes)
        {
            const auto changed = fileRow("Mesh", form.mesh, meshes);
            return dragRow(
                       "Fitted to", form.fit, 0.005f, 0.f, FLT_MAX, "%.3f",
                       "The size its largest extent is scaled to before the placement's scale; 0 keeps the mesh's own "
                       "size (meshes load with their smallest extent as 1)"
                   )
                || changed;
        }

        // The rows of a tube path's points, each one removable while more than two are left, and a point added beyond
        // the last one, as far as that lies from the one before
        bool pathRows(std::vector<Float3>& path)
        {
            auto changed = false;
            ImGui::PushID("Path");
            if (groupNode(std::format("Path ({} points)###list", path.size()).c_str(), "",
                          ImGuiTreeNodeFlags_DefaultOpen))
            {
                std::optional<ASizeT> removed;
                const auto removable = path.size() > Two<ASizeT>();
                for (auto index = Zero<ASizeT>(); index < path.size(); ++index)
                {
                    auto& point = path[index];
                    const auto label = std::format("Point {}", index + 1);
                    changed |= row(label.c_str(), "A point the tube runs through, in the form's space", [&]
                    {
                        if (removable)
                        {
                            const auto room = ImGui::GetContentRegionAvail().x - buttonWidth("Remove")
                                - ImGui::GetStyle().ItemSpacing.x;
                            ImGui::SetNextItemWidth(std::max(room, 1.f));
                        }
                        std::array shown{static_cast<float>(x(point)), static_cast<float>(y(point)),
                                         static_cast<float>(z(point))};
                        const auto dragged =
                            ImGui::DragFloat3("##value", shown.data(), 0.005f, -FLT_MAX, FLT_MAX, "%.3f");
                        if (dragged)
                        {
                            point = Float3(static_cast<Float>(shown[0]), static_cast<Float>(shown[1]),
                                           static_cast<Float>(shown[2]));
                        }
                        if (removable)
                        {
                            ImGui::SameLine();
                            if (ImGui::Button("Remove"))
                            {
                                removed = index;
                            }
                        }
                        return dragged;
                    });
                }
                if (removed)
                {
                    path.erase(path.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                if (path.size() < FormModel::MaxPathPoints)
                {
                    propertyRow("");
                    if (ImGui::Button("Add point"))
                    {
                        if (path.size() < Two<ASizeT>())
                        {
                            path.push_back(path.empty() ? Zero<Float3>() : path.back() + OneX<Float3>());
                        }
                        else
                        {
                            path.push_back(path.back() + (path.back() - path[path.size() - 2]));
                        }
                        changed = true;
                    }
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a lathe's profile: its points (radius, height), each one removable while more than two are left,
        // and a point added halfway along the last segment
        bool profileRows(std::vector<Float2>& profile)
        {
            auto changed = false;
            ImGui::PushID("Profile");
            if (groupNode(std::format("Profile ({} points)###list", profile.size()).c_str(), "",
                          ImGuiTreeNodeFlags_DefaultOpen))
            {
                std::optional<ASizeT> removed;
                const auto removable = profile.size() > Two<ASizeT>();
                for (auto index = Zero<ASizeT>(); index < profile.size(); ++index)
                {
                    auto& point = profile[index];
                    const auto label = std::format("Point {}", index + 1);
                    changed |= row(label.c_str(), "Its radius (at least 0) and height in the form's space", [&]
                    {
                        if (removable)
                        {
                            const auto room = ImGui::GetContentRegionAvail().x - buttonWidth("Remove")
                                - ImGui::GetStyle().ItemSpacing.x;
                            ImGui::SetNextItemWidth(std::max(room, 1.f));
                        }
                        std::array shown{static_cast<float>(x(point)), static_cast<float>(y(point))};
                        const auto dragged =
                            ImGui::DragFloat2("##value", shown.data(), 0.005f, -FLT_MAX, FLT_MAX, "%.3f");
                        if (dragged)
                        {
                          point =
                              Float2(max(static_cast<Float>(shown[0]), Zero<Float>()), static_cast<Float>(shown[1]));
                        }
                        if (removable)
                        {
                            ImGui::SameLine();
                            if (ImGui::Button("Remove"))
                            {
                                removed = index;
                            }
                        }
                        return dragged;
                    });
                }
                if (removed)
                {
                    profile.erase(profile.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                if (profile.size() < raytracer::Lathe::MaxPoints)
                {
                    propertyRow("");
                    if (ImGui::Button("Add point"))
                    {
                        // halfway along the last segment, which it doesn't change yet
                        if (profile.size() < Two<ASizeT>())
                        {
                            profile.push_back(profile.empty() ? Zero<Float2>() : profile.back() + OneY<Float2>());
                        }
                        else
                        {
                          profile.insert(
                              profile.end() - 1, Half<Float2>() * (profile[profile.size() - 2] + profile.back())
                          );
                        }
                        changed = true;
                    }
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a clearing's outline: its corners (x, z), each one removable while more than three are left, and
        // a corner added halfway along the side from the last one to the first
        bool outlineRows(std::vector<Float2>& outline)
        {
            constexpr ASizeT Least = 3;
            auto changed = false;
            std::optional<ASizeT> removed;
            const auto removable = outline.size() > Least;
            for (auto index = Zero<ASizeT>(); index < outline.size(); ++index)
            {
                auto& corner = outline[index];
                const auto label = std::format("Corner {}", index + 1);
                changed |= row(label.c_str(), "Its place along x and z in the landscape's space", [&]
                {
                    if (removable)
                    {
                        const auto room = ImGui::GetContentRegionAvail().x - buttonWidth("Remove")
                            - ImGui::GetStyle().ItemSpacing.x;
                        ImGui::SetNextItemWidth(std::max(room, 1.f));
                    }
                    std::array shown{static_cast<float>(x(corner)), static_cast<float>(y(corner))};
                    const auto dragged = ImGui::DragFloat2("##value", shown.data(), 0.01f, -FLT_MAX, FLT_MAX, "%.3f");
                    if (dragged)
                    {
                        corner = Float2(static_cast<Float>(shown[0]), static_cast<Float>(shown[1]));
                    }
                    if (removable)
                    {
                        ImGui::SameLine();
                        if (ImGui::Button("Remove"))
                        {
                            removed = index;
                        }
                    }
                    return dragged;
                });
            }
            if (removed)
            {
                outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
            }
            propertyRow("");
            if (ImGui::Button("Add corner"))
            {
                outline.push_back(Half<Float2>() * (outline.back() + outline.front()));
                changed = true;
            }
            return changed;
        }

        // The rows of the objects that a clearing or a cut lies around, by their names: each one removable, and one
        // added from the scene's, those that stand on the ground too if grounded
        bool objectNameRows(
            std::vector<std::string>& names, const std::vector<ObjectModel>& objects, const bool grounded,
            const char* help
        )
        {
            auto changed = false;
            std::optional<ASizeT> removed;
            for (auto index = Zero<ASizeT>(); index < names.size(); ++index)
            {
                ImGui::PushID(static_cast<int>(index));
                propertyRow(index == Zero<ASizeT>() ? "Objects" : "");
                if (ImGui::Button("Remove"))
                {
                    removed = index;
                }
                ImGui::SameLine();
                const auto there = std::ranges::find(objects, names[index], &ObjectModel::name) != objects.end();
                if (there)
                {
                    ImGui::TextUnformatted(names[index].c_str());
                }
                else
                {
                    ImGui::TextColored(ErrorColor, "%s (not in the scene)", names[index].c_str());
                }
                ImGui::PopID();
            }
            if (removed)
            {
                names.erase(names.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
            }
            return row("Add object", help,
                       [&]
                       {
                           auto added = false;
                           ImGui::SetNextItemWidth(-FLT_MIN);
                           if (!ImGui::BeginCombo("##value", names.empty() ? "(none yet)" : ""))
                           {
                               return false;
                           }
                           std::vector<std::string> offered;
                           for (const auto& object : objects)
                           {
                               if (!object.name.empty() && object.form.kind != FormKind::Plane
                                   && object.form.kind != FormKind::Landscape
                                   && (grounded || object.placement.anchor != Anchor::Ground)
                                   && std::ranges::find(names, object.name) == names.end())
                               {
                                   offered.push_back(object.name);
                               }
                           }
                           std::ranges::sort(offered);
                           offered.erase(std::ranges::unique(offered).begin(), offered.end());
                           ImGuiListClipper clipper;
                           clipper.Begin(static_cast<int>(offered.size()));
                           while (clipper.Step())
                           {
                               for (auto index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                               {
                                   if (const auto& name = offered[static_cast<ASizeT>(index)];
                                       ImGui::Selectable(name.c_str()))
                                   {
                                       names.push_back(name);
                                       added = true;
                                   }
                               }
                           }
                           ImGui::EndCombo();
                           return added;
                       }) || changed;
        }

        // The rows of a landscape's clearing; level: the height it came to, none where it levels nothing (or before
        // it is compiled)
        bool clearingRows(
            ClearingModel& clearing, const std::vector<ObjectModel>* const objects, const std::optional<Float> level
        )
        {
            constexpr auto* ShapeHelp = "In the landscape's own space, x to the right and z to the front";
            const auto ofObjects = clearing.shape == ClearingShape::Objects;
            auto changed = objects || ofObjects ? choiceRow("Shape", clearing.shape, ClearingShapes, ShapeHelp)
                                                : choiceRow("Shape", clearing.shape, PlainClearingShapes, ShapeHelp);
            if (clearing.shape == ClearingShape::Outline && clearing.points.empty())
            {
                // the rectangle it was, for a start
                const auto half = Half<Float2>() * clearing.size;
                const auto across = half * Float2(One<Float>(), NegativeOne<Float>());
                clearing.points = {
                    clearing.position - half, clearing.position + across, clearing.position + half,
                    clearing.position - across
                };
            }
            if (clearing.shape == ClearingShape::Rectangle || clearing.shape == ClearingShape::Disc)
            {
                changed |= dragRow("Position", clearing.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                                   "Its middle along x and z");
            }
            switch (clearing.shape)
            {
            case ClearingShape::Rectangle:
                if (dragRow("Size", clearing.size, 0.01f, FLT_MIN, FLT_MAX, "%.3f", "Its sides along x and z"))
                {
                    clearing.size = max(clearing.size, Float2(static_cast<Float>(FLT_MIN)));
                    changed = true;
                }
                changed |= dragRow("Rotation (deg)", clearing.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f",
                                   "About the y axis, as an object's");
                break;
            case ClearingShape::Disc:
                changed |= dragRow("Radius", clearing.radius, 0.01f, FLT_MIN, FLT_MAX, "%.3f", {},
                                   ImGuiSliderFlags_AlwaysClamp);
                break;
            case ClearingShape::Outline:
                changed |= outlineRows(clearing.points);
                break;
            case ClearingShape::Objects:
                if (objects)
                {
                    changed |= objectNameRows(
                        clearing.objects, *objects, true,
                        "One of the scene's objects: the clearing lies around all of its objects together, under the "
                        "lowest of them, and follows them. Not planes, which have no bounds, and landscapes"
                    );
                }
                break;
            }
            changed |= dragRow("Margin", clearing.margin, 0.005f, 0.f, FLT_MAX, "%.3f",
                               "How far the level ground reaches beyond the shape", ImGuiSliderFlags_AlwaysClamp);
            changed |= dragRow("Blend", clearing.blend, 0.005f, 0.f, FLT_MAX, "%.3f",
                               "Over how much more than the margin it blends into the ground around it; 0 is a cliff",
                               ImGuiSliderFlags_AlwaysClamp);
            const auto shown = level ? std::format(": {:.3f}", *level) : std::string();
            changed |= optionalRow(
                "Height", clearing.height, level.value_or(Zero<Float>()),
                (ofObjects ? "the objects' lowest point" : "the mean of the ground") + shown, 0.005f, -FLT_MAX, "%.3f",
                "The level ground's height above the landscape's sea. Where clearings overlap, the lowest counts"
            );
            if (ofObjects && !level)
            {
                noteRow("Levels nothing: none of its objects is in the scene");
            }
            return changed;
        }

        // The rows of what is cut out of a landscape; objects: the scene's, null for the forms of operands, lights and
        // fogs
        bool cutRows(
            LandscapeCutModel& cut, const std::vector<ObjectModel>* const objects,
            const std::vector<std::string>& meshes, const MaterialRows& materialRows, const MaterialModel& around
        )
        {
            auto changed = false;
            const auto ofObjects = cut.shape == CutShape::Objects;
            if (objects || ofObjects)
            {
                changed |= choiceRow("Volume", cut.shape, CutShapes,
                                     "A solid of its own in the landscape's space, or the box around objects of the "
                                     "scene, which it follows");
            }
            if (cut.shape == CutShape::Solid)
            {
                return layerOperandRows(cut.solid, meshes, materialRows, around) || changed;
            }
            if (objects)
            {
                changed |= objectNameRows(
                    cut.objects, *objects, false,
                    "One of the scene's objects: the box lies around all of its objects together, turned as they fill "
                    "it best. Not planes, which have no bounds, landscapes and what stands on the ground, whose "
                    "height follows from the cuts"
                );
            }
            changed |= dragRow("Margin", cut.margin, 0.002f, 0.f, FLT_MAX, "%.3f",
                               "How far the box reaches beyond the objects to all sides", ImGuiSliderFlags_AlwaysClamp);
            if (cut.objects.empty())
            {
                noteRow("Cuts nothing: it has no objects");
            }
            return ownMaterialRows(cut.solid, materialRows, around, "The walls in a material of their own, starting "
                                   "from the landscape's; else they are its ground")
                || changed;
        }

        // A box for a start, half in the ground at the landscape's middle
        [[nodiscard]] LandscapeCutModel newCut(
            const LandscapeModel& landscape, const std::optional<CompiledLandscapeInfo>& info
        )
        {
            LandscapeCutModel cut;
            cut.solid.form = FormModel::of(FormKind::Box);
            cut.solid.placement.scale = Float3(static_cast<Float>(0.1) * min(x(landscape.size), y(landscape.size)));
            if (info)
            {
                cut.solid.placement.translation =
                    Float3(Zero<Float>(), Half<Float>() * (info->lowest + info->highest), Zero<Float>());
            }
            return cut;
        }

        // The rows of what a landscape is generated from; info: what came of it (none for the forms of operands, lights
        // and fogs), objects: the scene's, which its clearings and cuts may lie around (null for those forms); meshes,
        // materialRows and around for the cuts (operandRows)
        bool landscapeRows(
            LandscapeModel& landscape, const std::vector<ObjectModel>* const objects,
            const std::optional<CompiledLandscapeInfo>& info, const std::vector<std::string>& meshes,
            const MaterialRows& materialRows, const MaterialModel& around
        )
        {
            constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
            auto changed = seedRow("Seed", landscape.seed, "Another landscape of the same kind");
            if (dragRow("Size", landscape.size, 0.02f, FLT_MIN, FLT_MAX, "%.3f", "Its sides along x and z"))
            {
                landscape.size = max(landscape.size, Float2(static_cast<Float>(FLT_MIN)));
                changed = true;
            }
            changed |= dragRow("Height", landscape.height, 0.005f, 0.f, FLT_MAX, "%.3f",
                               "How high the ground would rise without rivers, which take their share", AlwaysClamp);
            // a level ground has no hills
            if (landscape.height > Zero<Float>())
            {
                changed |= dragRow("Hills apart", landscape.featureSize, 0.01f, FLT_MIN, FLT_MAX, "%.3f",
                                   "How far apart the largest hills are", AlwaysClamp);
                changed |= sliderRow("Roughness", landscape.roughness, 0.f, 1.f, "%.2f",
                                     "How strong each size of hills is, as a share of the one twice as large: 0 the "
                                     "largest alone");
                changed |= sliderRow("Ridges", landscape.ridges, 0.f, 1.f, "%.2f",
                                     "How much of the ground is ridges between round valleys; 0: hills and hollows "
                                     "alike");
                changed |= dragRow("Warp", landscape.warp, 0.002f, 0.f, FLT_MAX, "%.3f",
                                   "How far the hills are pushed about sideways, in their sizes", AlwaysClamp);
                changed |= dragRow("Shore", landscape.edge, 0.01f, 0.f, FLT_MAX, "%.3f",
                                   "Over which width the ground sinks to the sea towards the edges: an island. 0: cut "
                                   "off as it stands", AlwaysClamp);
                changed |= dragRow("Erosion", landscape.erosion, 0.01f, 0.f, FLT_MAX, "%.2f",
                                   "How long rivers wear the ground down while it rises, times how strong they are: "
                                   "about 1 cuts valleys, 10 leaves low hills, 0 none", AlwaysClamp);
                changed |= sliderRow("Steepest (deg)", landscape.steepest, 0.f, 90.f, "%.1f",
                                     "The slope up to which the ground holds: 30 to 45 for scree, 90 for rock that "
                                     "stands upright");
                landscape.roughness = clamp(landscape.roughness, Zero<Float>(), One<Float>());
                landscape.ridges = clamp(landscape.ridges, Zero<Float>(), One<Float>());
                landscape.steepest = clamp(landscape.steepest, Zero<Float>(), static_cast<Float>(90));
            }
            changed |= dragRow("Depth", landscape.depth, 0.005f, 0.f, FLT_MAX, "%.3f",
                               "How far the block reaches below its lowest ground", AlwaysClamp);
            changed |= row("Resolution",
                           "The grid cells along its longer side: a square of 256 has 0.13 million faces, one of 1024 "
                           "2.1 million, and gigabytes from 3000 on",
                           [&]
                           {
                               return ImGui::DragInt("##value", &landscape.resolution, 1.f, 1,
                                                     LandscapeModel::MaxResolution, "%d", AlwaysClamp);
                           });
            if (info)
            {
                propertyRow("Ground", "Its lowest and highest point above the sea, after the rivers and the clearings");
                ImGui::TextDisabled("%.3f to %.3f", static_cast<double>(info->lowest),
                                    static_cast<double>(info->highest));
                propertyRow("Generated", "How long it took the last time, with its KD-tree, and what it takes");
                ImGui::TextDisabled("in %.0f ms, %.1f MB", 1e3 * info->seconds,
                                    static_cast<double>(info->bytes) / 1e6);
            }

            ImGui::PushID("Clearings");
            auto& clearings = landscape.clearings;
            if (groupNode(std::format("Clearings ({})###list", clearings.size()).c_str(), "",
                          ImGuiTreeNodeFlags_DefaultOpen))
            {
                std::optional<ASizeT> removed;
                for (auto index = Zero<ASizeT>(); index < clearings.size(); ++index)
                {
                    auto& clearing = clearings[index];
                    ImGui::PushID(static_cast<int>(index));
                    if (groupNode(std::format("Clearing {}###clearing", index + 1).c_str(),
                                  nameOf(ClearingShapes, clearing.shape), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        const auto level = info && index < info->clearingHeights.size() ? info->clearingHeights[index]
                                                                                        : std::nullopt;
                        changed |= clearingRows(clearing, objects, level);
                        propertyRow("");
                        if (ImGui::Button("Remove"))
                        {
                            removed = index;
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removed)
                {
                    clearings.erase(clearings.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                propertyRow("", "A place that is kept level: a building site, a road, the shore of a lake");
                if (ImGui::Button("Add clearing"))
                {
                    clearings.emplace_back();
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();

            ImGui::PushID("Cuts");
            auto& cuts = landscape.cuts;
            if (groupNode(std::format("Cuts ({})###list", cuts.size()).c_str(), "", ImGuiTreeNodeFlags_DefaultOpen))
            {
                std::optional<ASizeT> removed;
                for (auto index = Zero<ASizeT>(); index < cuts.size(); ++index)
                {
                    auto& cut = cuts[index];
                    ImGui::PushID(static_cast<int>(index));
                    if (groupNode(std::format("Cut {}###cut", index + 1).c_str(),
                                  cut.shape == CutShape::Solid ? layerOperandSummary(cut.solid) : "around objects",
                                  ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        changed |= cutRows(cut, objects, meshes, materialRows, around);
                        propertyRow("");
                        if (ImGui::Button("Remove"))
                        {
                            removed = index;
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removed)
                {
                    cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                if (info && info->cutsMissing)
                {
                    noteRow("The landscape stays whole: a cut is no finite solid (a mesh that isn't closed), or they "
                            "are too many", &ErrorColor);
                }
                propertyRow("", "A solid that is taken out of the ground: a cellar, a tunnel, the pit of a house. No "
                                "plant stands over its opening");
                if (ImGui::Button("Add cut"))
                {
                    cuts.push_back(newCut(landscape, info));
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // A whole number of at least least, typed or dragged
        bool countRow(const char* label, int& count, const int least, const int most, const std::string& help)
        {
            return row(label, help, [&]
            {
                return ImGui::DragInt("##value", &count, 0.2f, least, most, "%d", ImGuiSliderFlags_AlwaysClamp);
            });
        }

        // A share from 0 to 1, or a bend from -1 to 1 (least)
        bool shareRow(const char* label, Float& share, const std::string& help, const float least = 0.f)
        {
            const auto changed = sliderRow(label, share, least, 1.f, "%.2f", help);
            share = clamp(share, static_cast<Float>(least), One<Float>());
            return changed;
        }

        bool degreesRow(const char* label, Float& angle, const std::string& help)
        {
            return dragRow(label, angle, 0.2f, -FLT_MAX, FLT_MAX, "%.1f", help);
        }

        // The rows of one level of a tree's branches
        bool treeBranchesRows(TreeBranchesModel& branches)
        {
            auto changed = countRow("Count", branches.count, 0, TreeModel::MaxCount,
                                    "How many grow on what carries them, at most: short ones carry fewer");
            changed |= countRow("Per whorl", branches.perWhorl, 1, TreeModel::MaxCount,
                                "How many of them grow at one height, evenly around: a conifer's whorls");
            changed |= choiceRow("Arrangement", branches.arrangement, BranchArrangements,
                                 "On all sides, each turned against the one before, or to the left and right by turns");
            if (branches.arrangement == raytracer::BranchArrangement::Around)
            {
                changed |= degreesRow("Turn (deg)", branches.turn,
                                      "How far each one (each whorl) is turned against the one before");
            }
            changed |= shareRow("Bare", branches.bare, "The share of what carries them without any, from its base");
            changed |= dragRow("Length", branches.length, 0.002f, 0.f, FLT_MAX, "%.3f",
                               "As a share of the length of what carries them", ImGuiSliderFlags_AlwaysClamp);
            changed |= shareRow("Length, varied", branches.lengthVariation, "How much it differs, to either side");
            changed |= degreesRow("Angle (deg)", branches.angle, "Between them and what carries them, at its base");
            changed |= degreesRow("Angle at the tip", branches.tipAngle, "The same at its tip, in degrees");
            changed |= degreesRow("Angles, varied", branches.angleVariation,
                                  "How far the angles and the turn differ, to either side in degrees");
            changed |= shareRow("Bend", branches.bend, "Up to the light (1) or down by their weight (-1)", -1.f);
            changed |= degreesRow("Wobble (deg)", branches.wobble, "How far they wander off their way");
            return changed;
        }

        bool treeLeavesRows(TreeLeavesModel& leaves)
        {
            auto changed = countRow("Count", leaves.count, 0, TreeModel::MaxCount,
                                    "How many grow on one twig at most; 0: none");
            if (leaves.count == 0)
            {
                return changed;
            }
            changed |= shareRow("Share", leaves.share, "How many of them are there: 1 in summer, 0 in winter");
            if (!(leaves.share > Zero<Float>()))
            {
                return changed;
            }
            changed |= choiceRow("Shape", leaves.shape, LeafShapes);
            if (dragRow("Length", leaves.size, 0.001f, FLT_MIN, FLT_MAX, "%.4f"))
            {
                leaves.size = max(leaves.size, static_cast<Float>(FLT_MIN));
                changed = true;
            }
            changed |= shareRow("Length, varied", leaves.sizeVariation, "How much it differs, to either side");
            changed |= dragRow("Width", leaves.width, 0.002f, FLT_MIN, FLT_MAX, "%.3f", "As a share of their length",
                               ImGuiSliderFlags_AlwaysClamp);
            changed |= choiceRow("Arrangement", leaves.arrangement, BranchArrangements,
                                 "On all sides of the twig, or to the left and right by turns");
            changed |= shareRow("Bare", leaves.bare, "The share of the twig without leaves, from its base");
            changed |= degreesRow("Angle (deg)", leaves.angle, "Between them and their twig");
            changed |= degreesRow("Angle, varied", leaves.angleVariation, "How far it differs, to either side");
            changed |= shareRow("Bend", leaves.bend, "Up to the light (1) or down by their weight (-1)", -1.f);
            changed |= shareRow("Facing the sky", leaves.facing,
                                "How far they turn their upper sides up: 0 as they grow around the twig, 1 all "
                                "of them");
            return changed;
        }

        // The rows of a storm that went over a tree or a landscape's trees
        bool stormRows(StormModel& storm)
        {
            constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
            auto changed = dragRow("Wind (m/s)", storm.speed, 0.05f, 0.f, FLT_MAX, "%.1f",
                                   "Of a storm, at the treetops, its mean over some minutes: 17 is a gale, 25 a storm, "
                                   "33 a hurricane; 0: there was none", AlwaysClamp);
            if (storm.speed > Zero<Float>())
            {
                changed |= degreesRow("Wind from (deg)", storm.direction,
                                      "From -z (north) over +x (east): 270 from the west. It turns with the object");
                changed |= dragRow("Years ago", storm.yearsAgo, 0.05f, 0.f, FLT_MAX, "%.1f",
                                   "What the storm felled has rotted since", AlwaysClamp);
            }
            return changed;
        }

        // What is left of a tree that has lost that share of its wood's density (Peytavie et al. 2024)
        [[nodiscard]] const char* decayLabel(const Float decay) noexcept
        {
            constexpr std::array<std::pair<double, const char*>, 5> Stages{{
                {0.1, "withered, losing its leaves"}, {0.3, "bare, losing its twigs"},
                {0.5, "losing its branches"}, {0.7, "a broken trunk"}, {1e9, "a stump"},
            }};
            return std::ranges::find_if(Stages, [&](const auto& stage)
            {
                return decay < static_cast<Float>(stage.first);
            })->second;
        }

        // The rows of what a tree went through. ofPlants: of a landscape's kind, whose storm is the landscape's and
        // whose dead ones are a share of them; info: what came of it (none for the forms of lights and plants)
        bool conditionRows(
            TreeModel& tree, const std::optional<CompiledTreeInfo>& info, const StormModel* const landscapeStorm,
            const bool somePlantsDead
        )
        {
            constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
            auto& condition = tree.condition;
            const auto ofPlants = landscapeStorm != nullptr;
            const auto damage = treeDamage(tree, TreeChances{.seed = static_cast<UInt_32>(tree.seed)});
            const auto decay = info ? info->decay : damage.decay;
            const auto state = [&]
            {
                const auto rotten = decay > Zero<Float>() ? std::format(", {}", decayLabel(decay)) : "";
                switch (ofPlants ? raytracer::TreeFall::Standing : info ? info->fall : damage.fall)
                {
                case raytracer::TreeFall::Uprooted: return "uprooted" + rotten;
                case raytracer::TreeFall::Snapped: return "broken" + rotten;
                case raytracer::TreeFall::Standing: break;
                }
                const auto held = info && info->held ? ", held as it fell" : "";
                return (decay > Zero<Float>() ? "dead" + rotten : std::string("alive")) + held;
            }();
            if (!groupNode("Condition", state))
            {
                return false;
            }
            auto changed = shareRow("Shade", condition.shade,
                                    "Up to where along the trunk its branches died in the shade: high up in a dense "
                                    "wood, 0 in a meadow");
            if (!tree.branches.empty())
            {
                changed |= shareRow("Drought", condition.drought,
                                    ofPlants ? "The share of the water their crowns need that they lacked for years, "
                                               "on average: as much of each one dried out, from the top"
                                             : "The share of the water its crown needs that it lacked for years: as "
                                               "much of it dried out, from the top, where water has the farthest to go");
            }
            changed |= dragRow("Years dead", condition.yearsDead, 0.05f, 0.f, FLT_MAX, "%.1f",
                               ofPlants ? "For how many years all of them have been dead; 0: they live, but for the "
                                          "share above"
                                        : "For how many years it has been dead; 0: it lives", AlwaysClamp);
            if (!ofPlants)
            {
                changed |= stormRows(condition.storm);
            }
            const auto& storm = ofPlants ? *landscapeStorm : condition.storm;
            const auto stormy = storm.speed > Zero<Float>();
            if (condition.yearsDead > Zero<Float>() || somePlantsDead || stormy)
            {
                changed |= dragRow("Years to rot", condition.yearsToRot, 0.1f, FLT_MIN, FLT_MAX, "%.1f",
                                   "Until nothing but a low stump is left of a dead one: about 20 for a birch, 40 to "
                                   "100 for a conifer", AlwaysClamp);
                changed |= dragRow("Years to moss", condition.mossYears, 0.1f, 0.f, FLT_MAX, "%.1f",
                                   "Until moss has covered dead wood where it faces up: fewer where it is wet, 0 where "
                                   "it is too dry for any", AlwaysClamp);
                changed |= dragRow("Fungi per metre", condition.fungi, 0.02f, 0.f, FLT_MAX, "%.1f",
                                   "How many bracket fungi grow on a metre of a dead trunk once it has rotted for a "
                                   "while", AlwaysClamp);
            }
            if (stormy)
            {
                changed |= dragRow("Anchorage", condition.anchorage, 0.5f, 0.f, FLT_MAX, "%.0f",
                                   "How well its roots hold: the turning moment in Nm that tears them out, per kg of "
                                   "its stem; about 100 on wet or shallow, 200 on deep dry ground", AlwaysClamp);
                changed |= dragRow("Strength (MPa)", condition.strength, 0.1f, 0.f, FLT_MAX, "%.0f",
                                   "Its green wood's in bending: 36 for a spruce, 46 for a pine, 63 for a birch",
                                   AlwaysClamp);
                const auto winds = criticalWinds(tree);
                propertyRow("Falls at", ofPlants ? "The winds that tear out and break one of them on average ground"
                                                 : "The winds that tear it out with its roots and that break it, "
                                                   "while it lives");
                ImGui::TextDisabled("%.0f m/s, breaks at %.0f m/s", static_cast<double>(winds.uproots),
                                    static_cast<double>(winds.snaps));
            }
            ImGui::TreePop();
            return changed;
        }

        // The preset that the tree is, whatever its seed and what it went through; none for one of its own
        [[nodiscard]] std::optional<TreePreset> presetOf(const TreeModel& tree)
        {
            for (const auto& [preset, name] : TreePresets)
            {
                auto plain = treePresetForm(preset);
                plain.seed = tree.seed;
                plain.condition = tree.condition;
                if (plain == tree)
                {
                    return preset;
                }
            }
            return std::nullopt;
        }

        // The rows of what a tree is grown from; info: what came of it (none for the forms of lights and plants), take
        // gets the bark and the leaves of a kind that was picked, plants: the kind on a landscape that it is of with
        // the landscape's storm (nullptr each for a tree on its own)
        bool treeRows(
            TreeModel& tree, const std::optional<CompiledTreeInfo>& info,
            const std::function<void(const PlantModel&)>& take, const PlantsModel* const plants,
            const StormModel* const storm
        )
        {
            constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
            const auto preset = presetOf(tree);
            auto changed = row(
                "Kind of tree",
                take ? "Takes this kind's shape, bark and leaves in place of its own; the seed stays"
                     : "Takes this kind's shape in place of its own; the seed stays",
                [&]
                {
                    auto picked = false;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::BeginCombo("##value", preset ? nameOf(TreePresets, *preset) : "Its own"))
                    {
                        for (const auto& [each, name] : TreePresets)
                        {
                            // (the kind it is already changes nothing: picked again it would drop its edits' marks)
                            if (ImGui::Selectable(name, preset == each) && preset != each)
                            {
                                const auto plant = treePreset(each);
                                const auto seed = tree.seed;
                                const auto condition = tree.condition;
                                tree = plant.form.tree;
                                tree.seed = seed;
                                tree.condition = condition;
                                if (take)
                                {
                                    take(plant);
                                }
                                picked = true;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    return picked;
                }
            );
            changed |= seedRow("Seed", tree.seed, "Another tree of the same kind");
            changed |= dragRow("Height", tree.height, 0.01f, FLT_MIN, FLT_MAX, "%.3f", "Its trunk's length",
                               AlwaysClamp);
            changed |= dragRow("Trunk radius", tree.trunkRadius, 0.001f, FLT_MIN, FLT_MAX, "%.4f",
                               "At the ground, without the flare", AlwaysClamp);
            changed |= dragRow("Flare", tree.flare, 0.005f, 0.f, FLT_MAX, "%.2f",
                               "How much wider the trunk gets at the ground, as a share of its radius", AlwaysClamp);
            changed |= countRow("Trunks", tree.stems, 1, TreeModel::MaxCount, "How many rise from the ground");
            if (tree.stems > 1)
            {
                changed |= shareRow("Shorter ones", tree.stemVariation,
                                    "How much shorter than the first trunk the others may be");
            }
            changed |= degreesRow("Lean (deg)", tree.lean, "How far its trunks lean from upright");
            changed |= degreesRow("Lean, varied", tree.leanVariation, "How far that differs, to either side");
            changed |= countRow("Forks", tree.forks, 0, TreeModel::MaxForks, "How often each trunk divides in two");
            if (tree.forks > 0)
            {
                changed |= degreesRow("Fork angle (deg)", tree.forkAngle, "Between the two");
            }
            changed |= shareRow("Bend", tree.bend, "Of the trunk: up to the light (1) or down by the weight (-1)",
                                -1.f);
            changed |= degreesRow("Wobble (deg)", tree.wobble, "How far the trunk wanders off its way");
            if (!tree.branches.empty())
            {
                changed |= choiceRow("Crown", tree.crown, CrownShapes,
                                     "How long the branches on the trunk are by their height on it");
                changed |= dragRow("Thinning", tree.thinning, 0.005f, 0.f, FLT_MAX, "%.2f",
                                   "How much thinner a shorter branch is: the exponent of its length's share of the "
                                   "length of what carries it", AlwaysClamp);
            }
            changed |= countRow("Detail", tree.detail, 1, TreeModel::MaxDetail,
                                "The facets around and along a trunk, half as many on each level of branches after it");

            ImGui::PushID("Branches");
            if (groupNode(std::format("Branches ({})###list", tree.branches.size()).c_str(), ""))
            {
                changed |= entryNodes<TreeBranchesModel>(
                    tree.branches,
                    [&](const ASizeT index)
                    {
                        return index == Zero<ASizeT>() ? std::string("On the trunk")
                                                       : std::format("On level {}", index);
                    },
                    [&](const ASizeT index) { return std::format("up to {}", tree.branches[index].count); },
                    [&](const ASizeT index) { return treeBranchesRows(tree.branches[index]); }
                );
                propertyRow("", "Smaller branches on the last ones; the leaves move on to them");
                if (ImGui::Button("Add level"))
                {
                    tree.branches.emplace_back();
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            if (groupNode("Leaves", tree.leaves.count > 0 ? nameOf(LeafShapes, tree.leaves.shape) : "none"))
            {
                changed |= treeLeavesRows(tree.leaves);
                ImGui::TreePop();
            }
            changed |= conditionRows(tree, info, storm, plants && plants->dead > Zero<Float>());
            if (info)
            {
                propertyRow("Grown", "How long it took the last time, with its KD-tree, and what it takes");
                ImGui::TextDisabled("in %.0f ms, %.1f MB", 1e3 * info->seconds, static_cast<double>(info->bytes) / 1e6);
                propertyRow("Parts", "Its trunks and branches, and its leaves");
                ImGui::TextDisabled("%zu branches, %zu leaves", static_cast<size_t>(info->branches),
                                    static_cast<size_t>(info->leaves));
                if (info->limited)
                {
                    noteRow(std::format("More than {} faces: some of its parts are left out",
                                        raytracer::TreeParameters::MaxFacets), &ErrorColor);
                }
            }
            return changed;
        }

        // The rows of an analytic form's proportions, of a CSG form's operation and operands, of a CSG layer's
        // positives and cutouts (meshes: the names of data/meshes, for operands)
        // The rows of the form's proportions; a CSG form's operands with their materials, theirs starting from the
        // material around them (the object's, an outer operand's)
        bool formRows(FormModel& form, const std::vector<std::string>& meshes, const MaterialRows& materialRows,
                      const MaterialModel& around)
        {
            switch (form.kind)
            {
            case FormKind::Box:
                return choiceRow("Texture mapping", form.boxMapping, BoxMappings);
            case FormKind::Cone:
                {
                    const auto changed = proportionRow("Bottom radius", form.bottomRadius, Zero<Float>(), NoMaximum,
                                                       "At y = -1 before the placement");
                    return proportionRow("Top radius", form.topRadius, Zero<Float>(), NoMaximum,
                                         "At y = 1 before the placement; 0 makes it a cone, else a frustum") || changed;
                }
            case FormKind::Capsule:
                return proportionRow("Radius", form.radius, MinProportion, One<Float>(),
                                     "Its length is 2 before the placement: 1 makes it a sphere");
            case FormKind::RoundCone:
                {
                    const auto changed = proportionRow("Bottom radius", form.bottomRadius, MinProportion, One<Float>(),
                                                       "The lower sphere's; its length is 2 before the placement");
                    return proportionRow("Top radius", form.topRadius, MinProportion, One<Float>(),
                                         "The upper sphere's") || changed;
                }
            case FormKind::RoundBox:
                {
                    const auto changed = dragRow("Size", form.size, 0.005f, static_cast<float>(MinProportion), FLT_MAX,
                                                 "%.3f",
                                                 "The whole sides before the placement, whose scale would stretch the "
                                                 "round edges");
                    form.size = changed ? max(form.size, Float3(MinProportion)) : form.size;
                    return proportionRow("Rounding", form.rounding, Zero<Float>(), NoMaximum,
                                         "The edges' radius, at most half the smallest side") || changed;
                }
            case FormKind::RoundedCylinder:
                {
                    const auto changed = proportionRow("Radius", form.radius, MinProportion, NoMaximum,
                                                       "Its height is 2 before the placement, whose scale would "
                                                       "stretch the round rims");
                    return proportionRow("Rounding", form.rounding, Zero<Float>(), NoMaximum,
                                         "The rims' radius, at most the cylinder's and 1") || changed;
                }
            case FormKind::Torus:
                return proportionRow("Tube radius", form.tubeRadius, MinProportion, Half<Float>(),
                                     "The ring's outer radius is 1 before the placement: 0.5 closes its hole");
            case FormKind::CappedTorus:
                {
                    const auto changed = proportionRow("Tube radius", form.tubeRadius, MinProportion, Half<Float>(),
                                                       "The ring's outer radius is 1 before the placement");
                    return proportionRow("Angle (deg)", form.angle, One<Float>(), static_cast<Float>(360),
                                         "How far around it goes, between its round ends") || changed;
                }
            case FormKind::Link:
                {
                    const auto changed = proportionRow("Width", form.width, MinProportion, Two<Float>(),
                                                       "Its length is 2 before the placement: 2 makes it a ring");
                    return proportionRow("Tube radius", form.tubeRadius, MinProportion, Half<Float>(),
                                         "At most a quarter of the width, which closes its hole") || changed;
                }
            case FormKind::Pyramid:
                {
                    const auto sidesRow = [](const char* label, Float2& sides, const std::string& help)
                    {
                        const auto changed = dragRow(label, sides, 0.005f, 0.f, FLT_MAX, "%.3f", help);
                        sides = max(sides, Zero<Float2>());
                        return changed;
                    };
                    const auto changed = sidesRow("Bottom size", form.bottomSize,
                                                  "The whole sides along x and z at y = -1 before the placement");
                    return sidesRow("Top size", form.topSize,
                                    "At y = 1 before the placement; 0 makes it a pyramid, else a frustum") || changed;
                }
            case FormKind::Goursat:
                return proportionRow("Hollowness", form.hollowness,
                                     raytracer::Goursat::MinHollowness, raytracer::Goursat::MaxHollowness,
                                     "0 is the quartic sphere; hollow inside from 0.37, with a hole in each face from "
                                     "0.41, eight parts from 0.5");
            case FormKind::TubePath:
                {
                    const auto changed = pathRows(form.path);
                    return dragRow("Tube radius", form.tubeRadius, 0.002f, static_cast<float>(MinProportion), FLT_MAX,
                                   "%.3f", "The tube's radius around its path, round at its ends and bends") || changed;
                }
            case FormKind::Lathe:
                {
                    const auto changed = profileRows(form.profile);
                    return proportionRow("Smoothing (deg)", form.smoothing, Zero<Float>(), static_cast<Float>(180),
                                         "The largest turn of the profile at a point across which its normals are "
                                         "smoothed; 0 shows each segment's own") || changed;
                }
            case FormKind::CSG:
                {
                    auto changed = choiceRow("Operation", form.operation, CSGOperations,
                                             "Union: where either operand is. Intersection: where both are. "
                                             "Difference: where the first is and the second isn't");
                    for (auto index = Zero<ASizeT>(); index < form.operands.size(); ++index)
                    {
                        auto& operand = form.operands[index];
                        if (groupNode(index == Zero<ASizeT>() ? "First operand" : "Second operand",
                                      formName(operand.form), ImGuiTreeNodeFlags_DefaultOpen))
                        {
                            changed |= operandRows(operand, OperandFormKinds,
                                                   "A solid: not a disc or a tree; a mesh only where it is closed",
                                                   meshes,
                                                   materialRows, around);
                            ImGui::TreePop();
                        }
                    }
                    return changed;
                }
            case FormKind::CSGLayer:
                {
                    const auto defaults = FormModel::of(FormKind::CSGLayer);
                    auto changed = layerOperandListRows("Positives", "Positive", "Add positive", form.operands,
                                                        defaults.operands.front(), meshes, materialRows, around);
                    changed |= layerOperandListRows("Cutouts", "Cutout", "Add cutout", form.cutouts,
                                                    defaults.cutouts.front(), meshes, materialRows, around);
                    if (form.operands.empty())
                    {
                        noteRow("No positive solids: it doesn't show");
                    }
                    else if (layerOperandCount(form) > FormModel::MaxLayerOperands)
                    {
                        noteRow(std::format("More than {} solids in all: it doesn't show",
                                            FormModel::MaxLayerOperands));
                    }
                    return changed;
                }
            default:
                return false;
            }
        }

        // The landscapes' clearings and cuts around an object go on naming it by its new name, where no other object
        // has the former one
        void renameInLandscapes(std::vector<ObjectModel>& objects, const std::string& former, const std::string& name)
        {
            if (former.empty() || std::ranges::find(objects, former, &ObjectModel::name) != objects.end())
            {
                return;
            }
            for (auto& object : objects)
            {
                for (auto& clearing : object.form.landscape.clearings)
                {
                    std::ranges::replace(clearing.objects, former, name);
                }
                for (auto& cut : object.form.landscape.cuts)
                {
                    std::ranges::replace(cut.objects, former, name);
                }
            }
        }

        // Keeps each scale away from 0 (with its sign)
        void keepScale(Float3& scale) noexcept
        {
            const auto minimum = select(scale < Zero<Float3>(), Float3(-MinScale), Float3(MinScale));
            scale = select(abs(scale) < Float3(MinScale), minimum, scale);
        }

        // The rows of an object's or an operand's placement; a landscape stands by its sea, whatever its anchor.
        // ground: the scene has a landscape to stand on
        bool placementRows(PlacementModel& placement, const FormModel& form, const bool ground)
        {
            auto changed = false;
            if (dragRow("Scale", placement.scale, 0.005f, -FLT_MAX, FLT_MAX, "%.3f"))
            {
                keepScale(placement.scale);
                changed = true;
            }
            changed |= dragRow("Rotation (deg)", placement.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f",
                               "About x, then y, then z");
            changed |= dragRow("Translation", placement.translation, 0.01f, -FLT_MAX, FLT_MAX, "%.3f");
            if (form.kind == FormKind::Landscape)
            {
                return changed;
            }
            // (one that stands on the ground shows it where there is none any more, too)
            const auto grounded = ground || placement.anchor == Anchor::Ground;
            constexpr auto* GroundHelp = "What the translation places: the object's center, its bottom (it stands "
                                         "there), or its bottom as high above the landscape's ground there as y says, "
                                         "whatever the landscape's seed";
            if (form.kind == FormKind::Tree)
            {
                if (grounded)
                {
                    auto shown = placement.anchor == Anchor::Ground ? Anchor::Ground : Anchor::Center;
                    if (choiceRow("Placed by", shown, TreeAnchors, GroundHelp))
                    {
                        placement.anchor = shown;
                        changed = true;
                    }
                }
                return changed;
            }
            return (grounded ? choiceRow("Placed by", placement.anchor, GroundAnchors, GroundHelp)
                             : choiceRow("Placed by", placement.anchor, Anchors,
                                         "What the translation places: the object's center, or its bottom (it stands "
                                         "there)"))
                || changed;
        }

        // The rows of a CSG form's operand: its form of those kinds (a CSG form's operands in turn) and its placement
        // in the CSG form's space
        template <ASizeT Count>
        bool operandRows(FormOperandModel& operand, const std::array<Option<FormKind>, Count>& kinds, const char* help,
                         const std::vector<std::string>& meshes, const MaterialRows& materialRows,
                         const MaterialModel& around)
        {
            auto& form = operand.form;
            auto& placement = operand.placement;
            auto changed = false;
            if (choiceRow("Kind", form.kind, kinds, help))
            {
                auto changedForm = FormModel::of(form.kind);
                changedForm.boxMapping = form.boxMapping;
                if (form.kind == FormKind::Mesh)
                {
                    // a closed one, as large as the other forms (2 across)
                    changedForm.mesh = listedName(meshes, "bunny_low");
                    changedForm.fit = Two<Float>();
                }
                form = changedForm;
                changed = true;
            }
            changed |= formRows(form, meshes, materialRows, operand.material ? *operand.material : around);
            if (form.kind == FormKind::Mesh)
            {
                changed |= meshRows(form, meshes);
            }
            if (form.kind == FormKind::Landscape)
            {
                changed |= landscapeRows(form.landscape, nullptr, std::nullopt, meshes, materialRows,
                                         operand.material ? *operand.material : around);
            }
            if (groupNode("Placement", "", ImGuiTreeNodeFlags_DefaultOpen))
            {
                changed |= placementRows(placement, form, false);
                ImGui::TreePop();
            }
            return ownMaterialRows(operand, materialRows, around,
                                   "Its surface in a material of its own (where its form's operands don't have one), "
                                   "starting from the one around it; else the object's or the outer operand's")
                || changed;
        }

        bool ownMaterialRows(
            FormOperandModel& operand, const MaterialRows& materialRows, const MaterialModel& around, const char* help
        )
        {
            // (a light's and a fog's form have no materials)
            if (!materialRows)
            {
                return false;
            }
            auto changed = false;
            auto own = operand.material.has_value();
            if (row("Own material", help, [&] { return ImGui::Checkbox("##value", &own); }))
            {
                operand.material = own ? std::optional(around) : std::nullopt;
                changed = true;
            }
            if (operand.material
                && groupNode("Material", nameOf(MaterialTypes, operand.material->type), ImGuiTreeNodeFlags_DefaultOpen))
            {
                changed |= materialRows(*operand.material);
                ImGui::TreePop();
            }
            return changed;
        }

        std::string layerOperandSummary(const FormOperandModel& operand)
        {
            const auto& [nx, ny, nz] = operand.count;
            return operand.copies() > One<ASizeT>()
                       ? std::format("{}, {} x {} x {}", formName(operand.form), nx, ny, nz)
                       : formName(operand.form);
        }

        bool layerOperandRows(
            FormOperandModel& operand, const std::vector<std::string>& meshes, const MaterialRows& materialRows,
            const MaterialModel& around
        )
        {
            auto changed = operandRows(operand, LayerOperandFormKinds,
                                       "A finite solid: not a plane, a disc or a tree; a mesh only where it is closed",
                                       meshes, materialRows, around);
            changed |= row("Count", "The copies along x, y and z, around where the placement puts it", [&]
            {
                constexpr auto Most = static_cast<int>(FormModel::MaxLayerOperands);
                if (!ImGui::DragInt3("##value", operand.count.data(), 0.05f, 1, Most))
                {
                    return false;
                }
                for (auto& along : operand.count)
                {
                    along = std::clamp(along, 1, Most);
                }
                return true;
            });
            // (a single solid has no neighbour)
            if (operand.copies() > One<ASizeT>())
            {
                changed |= dragRow("Spacing", operand.spacing, 0.005f, -FLT_MAX, FLT_MAX, "%.3f",
                                   "From copy to copy along x, y and z");
            }
            return changed;
        }

        // The rows of a CSG layer's positives or cutouts: each one's form, placement and grid, a button that removes
        // it, and one that adds another
        bool layerOperandListRows(const char* label, const char* each, const char* add,
                                  std::vector<FormOperandModel>& operands, const FormOperandModel& added,
                                  const std::vector<std::string>& meshes, const MaterialRows& materialRows,
                                  const MaterialModel& around)
        {
            auto changed = false;
            ImGui::PushID(label);
            if (groupNode(std::format("{} ({})###list", label, operands.size()).c_str(), "",
                          ImGuiTreeNodeFlags_DefaultOpen))
            {
                std::optional<ASizeT> removed;
                for (auto index = Zero<ASizeT>(); index < operands.size(); ++index)
                {
                    auto& operand = operands[index];
                    ImGui::PushID(static_cast<int>(index));
                    if (groupNode(std::format("{} {}###operand", each, index + 1).c_str(),
                                  layerOperandSummary(operand), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        changed |= layerOperandRows(operand, meshes, materialRows, around);
                        propertyRow("");
                        if (ImGui::Button("Remove"))
                        {
                            removed = index;
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removed)
                {
                    operands.erase(operands.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                propertyRow("");
                if (ImGui::Button(add))
                {
                    operands.push_back(added);
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // A group node (groupNode) that a click on its label selects, as a light's or an object's; revealed opens it and
        // scrolls there where it is the selection, shown is the selection the explorer has shown
        [[nodiscard]] bool selectableNode(
            const char* label, const std::string& summary, const SceneSelection& item, SceneSelection& selection,
            SceneSelection& shown, const bool revealed
        )
        {
            const auto selected = selection == item;
            if (selected && revealed)
            {
                ImGui::SetNextItemOpen(true);
            }
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            const auto open = ImGui::TreeNodeEx(
                label,
                ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAllColumns
                    | (selected ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None)
            );
            if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
            {
                selection = item;
                shown = item;
            }
            if (selected && revealed)
            {
                ImGui::SetScrollHereY(0.25f);
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", summary.c_str());
            return open;
        }

        // The selection after the item was removed from its list: it stays with what it named, or goes with it
        void followRemoval(const SceneSelection& removed, SceneSelection& selection, SceneSelection& shown) noexcept
        {
            if (selection.kind != removed.kind)
            {
                return;
            }
            if (selection.index == removed.index)
            {
                selection = {};
            }
            else if (selection.index > removed.index)
            {
                --selection.index;
            }
            shown = selection;
        }

        // The rows of a background's portals: each one's name, middle, rotation and size, a button that removes it,
        // and one that adds another (the added one given). A click on a portal's label selects it (Light mode
        // outlines and drags it); a selection made elsewhere (reveal) opens its node and scrolls there, and
        // shown is the selection the explorer has shown
        bool portalListRows(
            std::vector<PortalModel>& portals, const PortalModel& added, SceneSelection& selection,
            SceneSelection& shown, const bool reveal
        )
        {
            auto changed = false;
            ImGui::PushID("Portals");
            const auto revealed = reveal && selection.kind == SelectionKind::Portal && selection.index < portals.size();
            if (revealed)
            {
                ImGui::SetNextItemOpen(true);
            }
            if (groupNode(std::format("Portals ({})###list", portals.size()).c_str(), "", ImGuiTreeNodeFlags_None))
            {
                std::optional<ASizeT> removed;
                for (auto index = Zero<ASizeT>(); index < portals.size(); ++index)
                {
                    auto& portal = portals[index];
                    ImGui::PushID(static_cast<int>(index));
                    const auto title = portal.name.empty() ? std::format("Portal {}", index + 1) : portal.name;
                    if (selectableNode((title + "###portal").c_str(),
                                       std::format("{:g} x {:g}", x(portal.size), y(portal.size)),
                                       {SelectionKind::Portal, index}, selection, shown, revealed))
                    {
                        changed |= nameRow(portal.name, "");
                        changed |= dragRow(
                            "Position", portal.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                            "The rectangle's middle: in an opening of a room (a window, a door), through which the "
                            "background's light comes in"
                        );
                        changed |= dragRow(
                            "Rotation", portal.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                            "Degrees about x, y and z, as objects rotate. Unturned the rectangle lies in the xy plane "
                            "and faces +z: the side of the room, whose points it counts for"
                        );
                        if (dragRow("Size", portal.size, 0.005f, FLT_MIN, FLT_MAX, "%.3f",
                                    "Its width (along x, unturned) and height (along y): the opening's"))
                        {
                            portal.size = max(portal.size, Float2(static_cast<Float>(FLT_MIN)));
                            changed = true;
                        }
                        propertyRow("");
                        if (ImGui::Button("Remove"))
                        {
                            removed = index;
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removed)
                {
                    portals.erase(portals.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                    followRemoval({SelectionKind::Portal, *removed}, selection, shown);
                }
                propertyRow("", "A portal shows nothing and blocks nothing: the points in front of it send more of "
                                "the background's shadow rays through it, which lowers the noise in a room lit "
                                "through its openings. The light stays what it is, also with a portal missing or "
                                "misplaced");
                if (ImGui::Button("Add portal"))
                {
                    portals.push_back(added);
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a fog; the values without an effect are left out (the place of one that is everywhere, the base
        // height without a falloff, the wisps' size without wisps, the softness of a form without an end); formNode:
        // the rows of its form
        bool fogRows(FogModel& fog, const std::function<bool(FormModel&)>& formNode, const CompiledObjectInfo& info,
                     const bool thermal)
        {
            auto changed = nameRow(fog.name, "");
            if (dragRow("Distance", fog.distance, std::max(0.0005f, static_cast<float>(fog.distance) * 0.01f), FLT_MIN,
                        FLT_MAX, "%.4g",
                        "The way over which the light falls to 1/e (37 %) in the fog: the shorter, the denser. A light "
                        "fog's is a few times the scene's size"))
            {
                fog.distance = std::max(fog.distance, static_cast<Float>(FLT_MIN));
                changed = true;
            }
            changed |= colorRows(
                "Colour", fog.color, false,
                "The share of the light the fog takes that it scatters, as a surface's colour: white mist, dark smoke"
            );
            if (thermal)
            {
                changed |= dragRow(
                    "Droplets", fog.dropletSize, 0.05f, 0.01f, FLT_MAX, "%.2f um",
                    std::format(
                        "How large the fog's droplets are across. A thermal camera sees through small ones: these take "
                        "{:.0f} % as much of the heat as of the light. Haze and smoke 1, thin fog 10, dense fog and "
                        "steam 20 and more", dropletHeatShare(fog.dropletSize) * static_cast<Float>(100)
                    ), ImGuiSliderFlags_AlwaysClamp
                );
            }
            changed |= sliderRow(
                "Anisotropy", fog.anisotropy, -0.999f, 0.999f, "%.3f",
                "Where the fog scatters the light to: 0 evenly to all sides, above it forwards (mist: bright halos "
                "around the lights, beams that shine towards the viewer), below it back"
            );
            changed |= choiceRow(
                "Shape", fog.shape, FogShapes,
                "What bounds the fog; it is never inside objects. Everywhere: all the space they leave free, which hides "
                "the background, a sky and its sun: they are infinitely far away. Form: any solid, a CSG form or a "
                "closed mesh too"
            );
            if (fog.shape != raytracer::FogShape::Everywhere)
            {
                changed |= dragRow("Position", fog.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f", "Its middle");
                changed |= dragRow("Rotation", fog.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                                   "Degrees about x, y and z, as objects rotate");
            }
            if (fog.shape == raytracer::FogShape::Form)
            {
                if (dragRow("Scale", fog.scale, 0.002f, FLT_MIN, FLT_MAX, "%.3f",
                            "The form's along its axes, before the rotation"))
                {
                    fog.scale = max(fog.scale, Float3(static_cast<Float>(FLT_MIN)));
                    changed = true;
                }
                changed |= formNode(fog.form);
            }
            else if (fog.shape != raytracer::FogShape::Everywhere)
            {
                if (dragRow("Size", fog.size, 0.01f, FLT_MIN, FLT_MAX, "%.3f", "Its whole sizes along its axes"))
                {
                    fog.size = max(fog.size, Float3(static_cast<Float>(FLT_MIN)));
                    changed = true;
                }
            }
            if (fog.shape != raytracer::FogShape::Everywhere && !info.infinite)
            {
                changed |= sliderRow(
                    "Softness", fog.softness, 0.f, 1.f, "%.2f",
                    "How far the fog thins out towards its bounds, as a share of the way to its middle (of a form's "
                    "deepest point): 0 a hard edge, 1 from the middle on"
                );
            }
            changed |= dragRow(
                "Falloff height", fog.falloffHeight, 0.005f, 0.f, FLT_MAX, "%.3f",
                "Ground mist: from the base height upwards the fog thins out to 1/e over each of these heights; 0 for "
                "a fog alike at every height"
            );
            if (fog.falloffHeight > Zero<Float>())
            {
                changed |= dragRow("Base height", fog.baseHeight, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                                   "The height from which it thins out; below it the fog is even");
            }
            changed |= sliderRow("Wisps", fog.wisps, 0.f, 1.f, "%.2f",
                                 "How much the fog varies from place to place: 0 even, 1 gaps between wisps twice as "
                                 "dense");
            if (fog.wisps > Zero<Float>())
            {
                if (dragRow("Wisp size", fog.wispSize, 0.005f, FLT_MIN, FLT_MAX, "%.3f", "The largest wisps' size"))
                {
                    fog.wispSize = std::max(fog.wispSize, static_cast<Float>(FLT_MIN));
                    changed = true;
                }
                changed |= seedRow("Wisp seed", fog.wispSeed, "Another pattern of the wisps");
            }
            return changed;
        }

        // The rows of an orbit's ellipse: how far it is from a circle, and where it comes nearest if it is one
        bool ellipseRows(OrbitModel& orbit, const char* const eccentricityHelp, const char* const nearestHelp)
        {
            const auto roundest = std::nextafter(1.f, 0.f);
            auto changed = dragRow("Eccentricity", orbit.eccentricity, 0.001f, 0.f, roundest, "%.4f",
                                   eccentricityHelp, ImGuiSliderFlags_AlwaysClamp);
            if (orbit.eccentricity > Zero<Float>())
            {
                changed |= dragRow("Nearest at", orbit.nearest, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg", nearestHelp);
            }
            return changed;
        }

        // The rows of an orbit around what it is around
        bool orbitRows(OrbitModel& orbit, const std::string& around)
        {
            auto changed = sizeRow("Distance", orbit.distance, "%.6g km",
                                   "From the middle of " + around + ": the mean of the least and the greatest one");
            changed |= sizeRow("Period", orbit.period, "%.5g days", "How long it takes once round, against the stars");
            changed |= dragRow("Inclination", orbit.inclination, 0.1f, 0.f, 180.f, "%.2f deg",
                               "Its orbit against the planet's around the sun: 0 in one plane with the sun, the "
                               "Moon's 5.14; beyond 90 it runs backwards",
                               ImGuiSliderFlags_AlwaysClamp);
            changed |= dragRow("Node", orbit.node, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                               "Where it crosses the plane of the planet's orbit northwards: the longitude from the "
                               "vernal equinox");
            changed |= dragRow("Start", orbit.start, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                               "Where on its orbit the year begins: degrees from that crossing");
            changed |= ellipseRows(
                orbit,
                "How far its orbit is from a circle, 0: it comes nearer by this share of the distance and goes as much "
                "farther, faster when it is near. The Moon's is 0.0549",
                "Where it comes nearest: degrees along its orbit from that crossing"
            );
            return changed;
        }

        // The rows of a sun's light, the first one's or a further one's
        bool sunLightRows(SunModel& sun)
        {
            auto changed = brightnessRow("Brightness", sun.brightness,
                                         "The factor of its light: 1 what its temperature and its size give, 0 no sun");
            if (sun.brightness > Zero<Float>())
            {
                changed |= sizeRow("Temperature", sun.temperature, "%.0f K",
                                   "Its surface's, which gives its light's colour and power: 3500 a red dwarf, 5772 "
                                   "the Sun, 10000 a white star");
                changed |= sizeRow("Radius", sun.radius, "%.6g km", "The Sun's is 695700 km");
            }
            return changed;
        }

        // A node with the rows of the first sun, which the planet circles
        bool firstSunRows(BackgroundModel& sky, const CelestialPlace& place)
        {
            auto& sun = sky.sun;
            const auto shines = sun.brightness > Zero<Float>();
            if (!groupNode("Sun", shines ? placeText(place) : "none"))
            {
                return false;
            }
            auto changed = sunLightRows(sun);
            // (it is where the others' orbits lie around as well)
            if (shines || !sky.suns.empty() || !sky.bodies.empty())
            {
                changed |= sizeRow("Distance", sun.orbit.distance, "%.6g km",
                                   "From the planet, the mean of the least and the greatest one: the Earth's is "
                                   "149597870.7 km");
            }
            if (shines || !sky.suns.empty() || !sky.bodies.empty() || sky.stars)
            {
                changed |= sizeRow("Year", sun.orbit.period, "%.6g days",
                                   "How long the planet takes around it, in its own days: the Earth 365.2422");
                changed |= dragRow("Year from", sun.orbit.start, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                                   "Where day 1 is: how far the sun has come from the vernal equinox then. The Earth's "
                                   "year begins at 280, shortly after the southern solstice (270)");
            }
            if (shines || !sky.suns.empty() || !sky.bodies.empty())
            {
                changed |= ellipseRows(
                    sun.orbit,
                    "How far the planet's orbit is from a circle, 0: it comes nearer to the sun by this share of the "
                    "distance and goes as much farther, so that the sun's light and size change over the year. The "
                    "Earth's is 0.0167, Mars's 0.093",
                    "Where the planet comes nearest to the sun: the sun's degrees from the vernal equinox then, the "
                    "Earth's 283 (January 4)"
                );
            }
            if (shines)
            {
                propertyRow("Place", "Where the place and the time put the sun: its elevation and its azimuth from "
                                     "north towards east, without the atmosphere's refraction. Below the horizon the "
                                     "sun is off and the sky of the sunset dims by e per degree (the model has no "
                                     "twilight)");
                ImGui::TextUnformatted(
                    std::format(
                        "{}, {}: {}", dateName(sky.day, sun.orbit.period), clockTime(sky.time), placeText(place)
                    ).c_str()
                );
                propertyRow("Size", "How wide its disc looks, the Sun's half a degree, from as far away as it is on "
                                    "this day");
                ImGui::TextUnformatted(
                    std::format("{:.3g} deg from {:.6g} km", Two<Float>() * place.angularRadius, place.distance).c_str()
                );
            }
            ImGui::TreePop();
            return changed;
        }

        // The rows of the further suns, a button that removes each and one that adds another; places: by all suns
        bool sunListRows(std::vector<SunModel>& suns, const CelestialPlaces& places)
        {
            auto changed = false;
            ImGui::PushID("Suns");
            if (groupNode(std::format("Further suns ({})###list", suns.size()).c_str(), ""))
            {
                changed = entryNodes<SunModel>(
                    suns,
                    [&](const ASizeT index)
                    {
                        return suns[index].name.empty() ? std::format("Sun {}", index + 2) : suns[index].name;
                    },
                    [&](const ASizeT index)
                    {
                        return suns[index].brightness > Zero<Float>() ? placeText(places.suns[index + 1]) : "none";
                    },
                    [&](const ASizeT index)
                    {
                        auto& sun = suns[index];
                        const auto& place = places.suns[index + 1];
                        auto edited = nameRow(sun.name, "");
                        edited |= sunLightRows(sun);
                        if (sun.brightness > Zero<Float>())
                        {
                            edited |= orbitRows(sun.orbit, "the first sun, which the planet circles");
                            propertyRow("Place", "Where its orbit and the time put it, from north towards east");
                            ImGui::TextUnformatted(placeText(place).c_str());
                            propertyRow("Size", "How wide its disc looks: the Sun's half a degree");
                            ImGui::TextUnformatted(sizeText(place).c_str());
                        }
                        return edited;
                    }
                );
                propertyRow("", "A sun that circles the first one: near it, the planet has two suns that rise and set "
                                "together");
                if (ImGui::Button("Add sun"))
                {
                    // a red dwarf close to the first one
                    auto& added = suns.emplace_back();
                    added.temperature = static_cast<Float>(3500);
                    added.radius = static_cast<Float>(450000);
                    added.orbit.distance = static_cast<Float>(25000000);
                    added.orbit.period = static_cast<Float>(25);
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a moon or a planet: those of its own surface alone
        bool bodyRows(CelestialBodyModel& body, const CelestialBodyPlace& place)
        {
            const auto isRock = body.surface == raytracer::sky::SurfaceKind::Rock;
            auto changed = nameRow(body.name, "");
            changed |= choiceRow("Around", body.around, OrbitCenters, "What it circles");
            changed |= orbitRows(body.orbit, body.around == OrbitCenter::Planet ? "the planet" : "the sun");
            changed |= sizeRow("Radius", body.radius, "%.6g km",
                               "The Moon's is 1737.4 km, the Earth's 6371, Saturn's 60268");
            propertyRow("Place", "Where its orbit and the time put it, seen from the ground: its elevation and its "
                                 "azimuth from north towards east");
            ImGui::TextUnformatted(placeText(place.place).c_str());
            propertyRow("Size", "How wide its disc looks: the Moon's half a degree");
            ImGui::TextUnformatted(sizeText(place.place).c_str());
            propertyRow("Phase", "How much of its disc the first sun lights: 0 new, 50 half, 100 full; and how much of "
                                 "that lies in the planet's shadow (a lunar eclipse)");
            ImGui::TextUnformatted(phaseText(place).c_str());
            changed |= brightnessRow("Brightness", body.brightness,
                                     "The factor of its light: 1 as faint as it is beside the day's sky");
            changed |= choiceRow("Surface", body.surface, SurfaceKinds,
                                 "A ball of rock, evenly bright when it is full, with craters and dark plains, or of "
                                 "gas, darker towards its edge, with bands of clouds");
            changed |= seedRow("Surface seed", body.seed, "Another surface");
            changed |= colorRows("Colour", body.color, false,
                                 isRock ? "How bright its full disc is per a white screen's in its place (the "
                                          "geometric albedo): the Moon's is 0.12 to 0.17"
                                        : "What its clouds reflect");
            if (isRock)
            {
                changed |= sliderRow("Plains", body.plains, 0.f, 1.f, "%.2f",
                                     "How much of it dark plains of lava cover");
                changed |= sliderRow("Craters", body.craters, 0.f, 1.f, "%.2f",
                                     "How rough its craters are: they show where the light grazes, along the edge of "
                                     "the night");
            }
            else
            {
                changed |= sliderRow("Bands", body.bands, 0.f, 1.f, "%.2f", "How much its bands differ");
                if (body.bands > Zero<Float>())
                {
                    changed |= sliderRow("Turbulence", body.turbulence, 0.f, 1.f, "%.2f",
                                         "How much its bands whirl into each other");
                }
            }
            changed |= dragRow("Axis tilt", body.axialTilt, 0.1f, 0.f, 180.f, "%.2f deg",
                               "Its axis against its orbit's: Saturn's 26.7. The bands and the rings lie about it",
                               ImGuiSliderFlags_AlwaysClamp);
            changed |= dragRow("Its day", body.rotationPeriod, 0.01f, 0.f, FLT_MAX, "%.3f days",
                               "Its turn about its axis, against the stars; 0: it always shows the same side to what "
                               "it circles, as most moons do",
                               ImGuiSliderFlags_AlwaysClamp);

            auto ringed = body.rings.has_value();
            if (row("Rings", "Rings of ice and dust about its equator", [&]
            {
                return ImGui::Checkbox("##value", &ringed);
            }))
            {
                body.rings = ringed ? std::optional{RingsModel{}} : std::nullopt;
                changed = true;
            }
            if (body.rings)
            {
                changed |= sizeRow("Rings from", body.rings->inner, "%.3g",
                                   "Where they begin, in the planet's radii from its middle: Saturn's at 1.24");
                changed |= sizeRow("Rings to", body.rings->outer, "%.3g", "Where they end: Saturn's at 2.27");
                changed |= sliderRow("Ring density", body.rings->opacity, 0.f, 1.f, "%.2f",
                                     "The share of the light straight through that the densest ring takes");
                changed |= colorRows("Ring colour", body.rings->color, false, "What their ice and dust reflect");
            }
            return changed;
        }

        // The rows of the moons and planets, a button that removes each and those that add another
        bool bodyListRows(std::vector<CelestialBodyModel>& bodies, const CelestialPlaces& places)
        {
            auto changed = false;
            ImGui::PushID("Bodies");
            if (groupNode(std::format("Moons and planets ({})###list", bodies.size()).c_str(), ""))
            {
                changed = entryNodes<CelestialBodyModel>(
                    bodies,
                    [&](const ASizeT index)
                    {
                        const auto& body = bodies[index];
                        return !body.name.empty() ? body.name
                               : body.surface == raytracer::sky::SurfaceKind::Rock
                                   ? std::format("Moon {}", index + 1)
                                   : std::format("Planet {}", index + 1);
                    },
                    [&](const ASizeT index)
                    {
                        const auto& place = places.bodies[index];
                        return placeText(place.place) + ", " + phaseText(place);
                    },
                    [&](const ASizeT index) { return bodyRows(bodies[index], places.bodies[index]); }
                );
                propertyRow("", "Its orbit, its size and the time put it where it is, as large and with the phase "
                                "that it has");
                if (ImGui::Button("Add moon"))
                {
                    bodies.emplace_back();
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Add planet"))
                {
                    // Saturn, as near as a moon
                    auto& added = bodies.emplace_back();
                    added.surface = raytracer::sky::SurfaceKind::Gas;
                    added.color = Color::linearSRGB(static_cast<Float>(0.75), static_cast<Float>(0.6),
                                                    static_cast<Float>(0.42));
                    added.radius = static_cast<Float>(60268);
                    added.orbit.distance = static_cast<Float>(1200000);
                    added.orbit.period = static_cast<Float>(15);
                    added.axialTilt = static_cast<Float>(26.7);
                    added.rotationPeriod = static_cast<Float>(0.444);
                    added.rings.emplace();
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a layer of clouds
        bool cloudRows(CloudsModel& clouds)
        {
            auto changed = nameRow(clouds.name, "");
            if (auto kind = clouds.kind; choiceRow(
                "Kind", kind, CloudKinds,
                "Cumulus: heaps with flat bases; stratocumulus: a low, broken blanket; altocumulus: a thin sheet of "
                "small puffs; cirrus: high veils of ice in strands along the wind; cumulonimbus: the towers of "
                "thunderstorms with their anvils. Another kind begins with the height, thickness, size, density and "
                "rain that it usually has"
            ))
            {
                auto usual = CloudsModel::of(kind);
                usual.name = std::move(clouds.name);
                usual.seed = clouds.seed;
                usual.cover = clouds.cover;
                usual.windDirection = clouds.windDirection;
                clouds = std::move(usual);
                changed = true;
            }
            changed |= seedRow("Cloud seed", clouds.seed, "Other clouds");
            changed |= sliderRow("Cover", clouds.cover, 0.f, 1.f, "%.2f", "The share of the sky that they cover");
            if (!(clouds.cover > Zero<Float>()))
            {
                return changed;
            }
            changed |= dragRow("Base height", clouds.height, 10.f, 0.f, FLT_MAX, "%.0f m",
                               "How high they begin above the ground: cumulus at about 1 km, altocumulus at 4, cirrus "
                               "at 9. After sunset the low sun reaches the high ones the longest",
                               ImGuiSliderFlags_AlwaysClamp);
            changed |= sizeRow("Thickness", clouds.thickness, "%.4g m", "How thick the layer is");
            changed |= sizeRow("Cloud size", clouds.size, "%.4g m", "How large its clouds are");
            changed |= sizeRow("Light falls in", clouds.distance, "%.4g m",
                               "The distance over which light falls to 1/e in the middle of a cloud, as in a fog: 10 "
                               "to 30 m in cumulus, over a kilometre in cirrus");
            if (clouds.height > Zero<Float>())
            {
                const auto ice = clouds.kind == CloudKind::Cirrus;
                changed |= dragRow(
                    ice ? "Falling ice" : "Rain", clouds.rain, ice ? 0.0005f : 0.05f, 0.f, FLT_MAX, "%.4g mm/h",
                    ice ? "What falls from them, in mm of water per hour: some hundredths hang in strands of one or "
                          "two kilometres below them, left behind by their wind"
                        : "What falls from them at their base, in mm of water per hour: 1 is light rain, 10 heavy, 50 "
                          "a cloudburst. The air takes it up again on its way: 1 loses half of it over the first "
                          "kilometre, a tenth is gone after one. The wind carries the clouds ahead of it",
                    ImGuiSliderFlags_AlwaysClamp
                );
            }
            changed |= dragRow("Wind speed", clouds.windSpeed, 0.1f, 0.f, FLT_MAX, "%.1f m/s",
                               "How fast the wind carries them on with the solar time",
                               ImGuiSliderFlags_AlwaysClamp);
            changed |= dragRow("Wind from", clouds.windDirection, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                               "Where the wind comes from, from north towards east: 270 a west wind. Cirrus is drawn "
                               "out along it");
            return changed;
        }

        // The rows of a sky's layers of clouds, a button that removes each and those that add another; passed: the
        // share of the first sun's light that they let through
        bool cloudListRows(std::vector<CloudsModel>& clouds, const Float passed)
        {
            auto changed = false;
            ImGui::PushID("Clouds");
            if (groupNode(std::format("Clouds ({})###list", clouds.size()).c_str(), ""))
            {
                changed = entryNodes<CloudsModel>(
                    clouds,
                    [&](const ASizeT index)
                    {
                        return clouds[index].name.empty() ? std::format("Clouds {}", index + 1) : clouds[index].name;
                    },
                    [&](const ASizeT index)
                    {
                        const auto& layer = clouds[index];
                        return std::format(
                            "{}, {:.0f} %", nameOf(CloudKinds, layer.kind), layer.cover * static_cast<Float>(100)
                        );
                    },
                    [&](const ASizeT index) { return cloudRows(clouds[index]); }
                );
                if (!clouds.empty())
                {
                    propertyRow("Sunlight", "How much of the first sun's light passes all clouds on average; the rest "
                                            "comes down scattered, or goes back up");
                    ImGui::TextUnformatted(
                        std::format("{:.0f} % comes through", passed * static_cast<Float>(100)).c_str()
                    );
                }
                propertyRow("", "A layer of clouds, lit by the suns and moons, from below too after sunset; it shades "
                                "the scene");
                if (ImGui::Button("Add cumulus"))
                {
                    clouds.push_back(CloudsModel::of(CloudKind::Cumulus));
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Add cirrus"))
                {
                    clouds.push_back(CloudsModel::of(CloudKind::Cirrus));
                    changed = true;
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            return changed;
        }

        // The rows of a sky's stars, which it may have or not; light: how bright they light a white surface
        bool starRows(std::optional<scenemodel::StarsModel>& stars, const Float light)
        {
            auto given = stars.has_value();
            auto changed = row("Stars", "Generated stars, as many of each brightness and colour as the Earth's sky "
                                        "has, turned by the place and the time", [&]
            {
                return ImGui::Checkbox("##value", &given);
            });
            if (changed)
            {
                stars = given ? std::optional{scenemodel::StarsModel{}} : std::nullopt;
            }
            if (!stars)
            {
                return changed;
            }
            changed |= seedRow("Star seed", stars->seed, "Other stars and clouds of them");
            changed |= brightnessRow(
                "Star brightness", stars->brightness,
                "The factor of their light: at 1 they are as faint as beside the day's sky, and can't be seen; a "
                "camera shows them at night by an exposure of 100000 to 1000000 times the day's"
            );
            changed |= sliderRow("Galaxy", stars->galaxy, 0.f, 1.f, "%.2f",
                                 "How much the faint stars gather in a band: 0 as many everywhere, 1 as in the Milky "
                                 "Way, with its clouds of stars and dust");
            if (stars->galaxy > Zero<Float>())
            {
                changed |= dragRow("Galaxy tilt", stars->galaxyTilt, 0.2f, 0.f, 180.f, "%.2f deg",
                                   "The angle between the band and the planet's equator: 62.87 for the Milky Way");
                changed |= dragRow("Galaxy node", stars->galaxyNode, 0.5f, -FLT_MAX, FLT_MAX, "%.2f deg",
                                   "The right ascension at which the band crosses the equator northwards: 282.86");
                changed |= dragRow("Galaxy middle", stars->galaxyCenter, 0.5f, -FLT_MAX, FLT_MAX, "%.2f deg",
                                   "Where the band is brightest: degrees along it from that crossing, -32.93");
            }
            propertyRow("Starlight", "How bright all the stars light a white surface among them: comparable with the "
                                     "lights' brightness");
            ImGui::TextUnformatted(std::format("a white surface to {:.2g}", light).c_str());
            return changed;
        }

        // The rows of the scene's fogs, a button that removes each and one that adds another. A click on a fog's label
        // selects it (Object mode outlines and drags it), a selection made elsewhere (reveal) opens its node, as the
        // portals'
        bool fogListRows(
            std::vector<FogModel>& fogs, const std::function<bool(FormModel&)>& formNode,
            const std::function<CompiledObjectInfo(ASizeT)>& infoOf, const bool thermal, SceneSelection& selection,
            SceneSelection& shown, const bool reveal
        )
        {
            auto changed = false;
            const auto revealed = reveal && selection.kind == SelectionKind::Fog && selection.index < fogs.size();
            if (revealed)
            {
                ImGui::SetNextItemOpen(true);
            }
            if (!groupNode(std::format("Fog ({})###fogs", fogs.size()).c_str(), "", ImGuiTreeNodeFlags_DefaultOpen))
            {
                return changed;
            }
            std::optional<ASizeT> removed;
            for (auto index = Zero<ASizeT>(); index < fogs.size(); ++index)
            {
                auto& fog = fogs[index];
                ImGui::PushID(static_cast<int>(index));
                const auto title = fog.name.empty() ? std::format("Fog {}", index + 1) : fog.name;
                if (selectableNode((title + "###fog").c_str(), std::format("1/e over {:g}", fog.distance),
                                   {SelectionKind::Fog, index}, selection, shown, revealed))
                {
                    changed |= fogRows(fog, formNode, infoOf(index), thermal);
                    propertyRow("");
                    if (ImGui::Button("Remove"))
                    {
                        removed = index;
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (removed)
            {
                fogs.erase(fogs.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
                followRemoval({SelectionKind::Fog, *removed}, selection, shown);
            }
            propertyRow("", "Fog dims what lies behind it, and the lights' beams, shadows and halos show in it. Fogs "
                            "that overlap add up; at most 8 count");
            if (ImGui::Button("Add fog"))
            {
                fogs.emplace_back();
                changed = true;
            }
            ImGui::TreePop();
            return changed;
        }

        // The names of the files with the extension in the directory, without it, sorted
        [[nodiscard]] std::vector<std::string> listDirectory(const char* directory, const char* extension)
        {
            std::vector<std::string> names;
            std::error_code error;
            for (std::filesystem::directory_iterator entry{directory, error}, end; !error && entry != end;
                 entry.increment(error))
            {
                if (entry->path().extension() == extension)
                {
                    names.push_back(entry->path().stem().string());
                }
            }
            std::ranges::sort(names);
            return names;
        }

        // The names of the files in the directory that have one of the extensions (any case), with it, added to the
        // names; sorted
        [[nodiscard]] std::vector<std::string> listWithExtensions(
            std::vector<std::string> names, const char* directory,
            const std::initializer_list<std::string_view> extensions
        )
        {
            std::error_code error;
            for (std::filesystem::directory_iterator entry{directory, error}, end; !error && entry != end;
                 entry.increment(error))
            {
                auto extension = entry->path().extension().string();
                std::ranges::transform(extension, extension.begin(), [](const unsigned char c)
                {
                    return static_cast<char>(std::tolower(c));
                });
                if (std::ranges::find(extensions, std::string_view{extension}) != extensions.end())
                {
                    names.push_back(entry->path().filename().string());
                }
            }
            std::ranges::sort(names);
            return names;
        }

        // The images of data/textures by the names scenes give them: a .ppm's without the extension, a scene-linear
        // image's (.pfm, .hdr, .exr, any case) and a .png's, .jpg's or .jpeg's with it; sorted
        [[nodiscard]] std::vector<std::string> listTextures()
        {
            return listWithExtensions(
                listDirectory("textures", ".ppm"), "textures", {".pfm", ".hdr", ".exr", ".png", ".jpg", ".jpeg"}
            );
        }

        // The meshes of data/meshes by the names scenes give them: an OFF file's without the extension, an OBJ or
        // glTF file's with it; sorted
        [[nodiscard]] std::vector<std::string> listMeshes()
        {
            return listWithExtensions(listDirectory("meshes", ".off"), "meshes", {".obj", ".gltf", ".glb"});
        }
    }

    SceneExplorer::SceneExplorer(HWND ownerIn) noexcept : owner(ownerIn)
    {
    }

    void SceneExplorer::listFiles()
    {
        if (listed)
        {
            return;
        }
        listed = true;
        meshes = listMeshes();
        textures = listTextures();
        gobos = listDirectory("gobos", ".ppm");
        profiles = listDirectory("ies", ".ies");
    }

    SceneExplorer::Changes SceneExplorer::draw(SceneSession& session, bool& open, const View& view)
    {
        Changes changes;
        listFiles();
        // (where the button went up outside the window)
        changes.scene = !ImGui::IsAnyMouseDown() && session.settle();
        // a selection made elsewhere (added, duplicated, deleted) opens its node and scrolls there, once
        const auto reveal = session.selection != shownSelection;
        shownSelection = session.selection;
        sensor = session.model().camera.sensor;

        ImGui::SetNextWindowPos(ImVec2(340.f, 10.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(480.f, 720.f), ImGuiCond_FirstUseEver);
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
            changes.scene |= drawFileButtons(session);
            if (!session.lastError().empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
                ImGui::TextWrapped("%s", session.lastError().c_str());
                ImGui::PopStyleColor();
            }
            ImGui::Separator();
            changes.scene |= drawEditButtons(session, view);

            constexpr auto Flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("scene", 2, Flags, ImVec2(0.f, ImGui::GetContentRegionAvail().y)))
            {
                const auto& style = ImGui::GetStyle();
                const auto labelWidth = ImGui::CalcTextSize("Index of refraction").x + LabelDepth * style.IndentSpacing;
                ImGui::TableSetupColumn("property", ImGuiTableColumnFlags_WidthFixed, labelWidth);
                ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);

                notesRow(session, session.edit().description, "The scene's, shown as its name's tooltip");
                const auto [sceneChanged, cameraChanged, sensorChanged, displayChanged, lensChanged, pickFocus] =
                    drawEnvironment(session, view, reveal);
                changes.scene |= sceneChanged;
                changes.camera |= cameraChanged;
                changes.sensor |= sensorChanged;
                changes.display |= displayChanged;
                changes.lens |= lensChanged;
                changes.pickFocus |= pickFocus;
                changes.scene |= drawLights(session, reveal);
                changes.scene |= drawObjects(session, reveal);
                ImGui::EndTable();
            }
        }
        ImGui::End();
        return changes;
    }

    bool SceneExplorer::drawFileButtons(SceneSession& session)
    {
        auto changed = false;
        if (ImGui::Button("Open..."))
        {
            changed |= discard.request(session.isDirty(), [this, &session]
            {
                const auto file = pickSceneFile(owner, false, "");
                return file && session.openFile(*file);
            });
        }
        changed |= discard.draw();
        const auto* reload = session.isDirty() ? "Reload (discard edits)" : "Reload";
        sameLineIfFits(buttonWidth(reload));
        if (ImGui::Button(reload))
        {
            changed |= session.reload();
        }
        sameLineIfFits(buttonWidth("Save"));
        ImGui::BeginDisabled(!session.hasFile());
        if (ImGui::Button("Save"))
        {
            session.save();
        }
        ImGui::EndDisabled();
        sameLineIfFits(buttonWidth("Save As..."));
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

    bool SceneExplorer::drawEditButtons(SceneSession& session, const View& view) const
    {
        auto changed = false;
        const auto& camera = session.model().camera;
        // the middle of the view, as far away as the scene camera's look-at point
        const auto place = cameraOfView(view.matrix, view.fieldOfView, lookAtDistance(camera)).lookAt;
        if (ImGui::Button("Add light"))
        {
            ImGui::OpenPopup("add light");
        }
        tooltip("A light in the middle of the view");
        if (ImGui::BeginPopup("add light"))
        {
            for (const auto& [type, name] : LightTypes)
            {
                if (ImGui::Selectable(name))
                {
                    session.addLight(newLight(type, place, camera));
                    changed = true;
                }
            }
            ImGui::EndPopup();
        }
        sameLineIfFits(buttonWidth("Add object"));
        if (ImGui::Button("Add object"))
        {
            ImGui::OpenPopup("add object");
        }
        tooltip("An object in the middle of the view");
        if (ImGui::BeginPopup("add object"))
        {
            for (const auto& [kind, name] : FormKinds)
            {
                if (ImGui::Selectable(name))
                {
                    session.addObject(newObject(kind, place, meshes));
                    changed = true;
                }
            }
            ImGui::EndPopup();
        }
        sameLineIfFits(buttonWidth("Duplicate"));
        ImGui::BeginDisabled(!session.hasSelection());
        if (ImGui::Button("Duplicate"))
        {
            changed |= session.duplicateSelection();
        }
        tooltip("A copy of the selected light, object, portal or fog, after it");
        sameLineIfFits(buttonWidth("Delete"));
        if (ImGui::Button("Delete"))
        {
            changed |= session.removeSelection();
        }
        ImGui::EndDisabled();
        return changed;
    }

    namespace
    {
        constexpr UInt_32 LeastBlades = 3;

        // The camera's lens: whether it has one, and then what a photographer sets; what these come to as readouts.
        // pickFocus: the button asked for the next click in the view
        bool lensRows(CameraModel& camera, const Float unitsPerMeter, const SceneExplorer::View& view, bool& pickFocus)
        {
            auto has = camera.lens.has_value();
            auto changed = row("Lens",
                               "A lens with an opening in the pinhole's place: what isn't in focus blurs into discs "
                               "of the opening's shape. Without one everything is sharp",
                               [&] { return ImGui::Checkbox("##value", &has); });
            if (changed)
            {
                camera.lens = has ? std::optional(LensModel()) : std::nullopt;
            }
            if (!camera.lens)
            {
                return changed;
            }
            auto& lens = *camera.lens;
            changed |= dragRow("F-number", lens.fNumber, std::max(0.01f, static_cast<float>(lens.fNumber) * 0.01f),
                               FLT_MIN, FLT_MAX, "f/%.3g",
                               "The focal length per the opening's diameter: the smaller, the wider the opening and "
                               "the stronger the blur", ImGuiSliderFlags_AlwaysClamp);
            auto atLookAt = !lens.focusDistance;
            if (row("Focus", "The plane in focus lies at the look-at point's distance, or at one of its own",
                    [&] { return ImGui::Checkbox("At the look-at point##value", &atLookAt); }))
            {
                lens.focusDistance = atLookAt ? std::nullopt : std::optional(lookAtDistance(camera));
                changed = true;
            }
            if (lens.focusDistance)
            {
                changed |= dragRow("Focus distance", *lens.focusDistance,
                                   std::max(1e-4f, static_cast<float>(*lens.focusDistance) * 0.005f), FLT_MIN, FLT_MAX,
                                   "%.4g", "How far from the camera the plane lies that is in focus, in the scene's "
                                   "units", ImGuiSliderFlags_AlwaysClamp);
            }
            propertyRow("");
            if (view.pickingFocus)
            {
                ImGui::TextDisabled("Click in the view ...");
            }
            else if (ImGui::Button("Focus on a click"))
            {
                pickFocus = true;
            }
            tooltip("The next click in the view sets the focus distance to what the image shows there");
            changed |= dragRow("Sensor width", lens.sensorWidth, 0.1f, FLT_MIN, FLT_MAX, "%.4g mm",
                               "The width of the sensor that takes the image's width (36 mm: a 35 mm film's frame). "
                               "With the field of view it gives the focal length, and that with the f-number the "
                               "opening: a larger sensor blurs more at the same f-number",
                               ImGuiSliderFlags_AlwaysClamp);
            auto bladed = lens.blades >= LeastBlades;
            if (row("Blades", "The opening's blades: the corners of the discs that lights out of focus blur into. "
                    "Without them it is round", [&] { return ImGui::Checkbox("##value", &bladed); }))
            {
                lens.blades = bladed ? UInt_32{6} : Zero<UInt_32>();
                changed = true;
            }
            if (bladed)
            {
                auto blades = static_cast<int>(std::min<UInt_32>(lens.blades, std::numeric_limits<int>::max()));
                if (countRow("Number", blades, static_cast<int>(LeastBlades), std::numeric_limits<int>::max(),
                             "How many blades the opening has"))
                {
                    lens.blades = static_cast<UInt_32>(blades);
                    changed = true;
                }
            }
            changed |= row("Diffraction",
                           "The opening's edge bends the light: rays around what is far brighter than the rest of the "
                           "image, as many as the blades (twice as many for an odd number), or a round opening's "
                           "glow. The smaller the opening, the stronger",
                           [&] { return ImGui::Checkbox("##value", &lens.diffraction); });
            if (const auto focal = focalLength(camera, unitsPerMeter, view.aspect); focal > Zero<Float>())
            {
                propertyRow("Focal length", "What the field of view, the sensor's width and the focus distance come "
                            "to, and with the f-number the opening's diameter");
                ImGui::TextUnformatted(
                    std::format("{:.4g} mm, opening {:.4g} mm", focal, focal / lens.fNumber).c_str()
                );
            }
            else
            {
                noteRow("No focus distance: the camera looks at its own position. It sees as a pinhole");
            }
            return changed;
        }
    }

    SceneExplorer::Changes SceneExplorer::drawEnvironment(SceneSession& session, const View& view, const bool reveal)
    {
        // a portal or a fog selected elsewhere: its nodes open down to it
        const auto revealsPortal = reveal && session.selection.kind == SelectionKind::Portal;
        if (revealsPortal || (reveal && session.selection.kind == SelectionKind::Fog))
        {
            ImGui::SetNextItemOpen(true);
        }
        Changes changes;
        if (!groupNode("Environment", "", ImGuiTreeNodeFlags_DefaultOpen))
        {
            return changes;
        }
        auto& model = session.edit();

        if (auto& camera = model.camera;
            groupNode("Camera", "from " + vector(camera.position), ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto cameraChanged = dragRow(
                "Position", camera.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                "Where the scene is seen from: opening the scene and resetting the camera (R) move the view there, "
                "Save keeps it"
            );
            cameraChanged |= dragRow("Look at", camera.lookAt, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                                     "The point in the middle of the view; the camera stays level with the horizon");
            // (the slider's ends are those of usual lenses; a typed angle may be any between 0 and 180 degrees)
            if (sliderRow("Field of view", camera.fieldOfView, 10.f, 120.f, "%.0f deg", "Vertical", 0))
            {
                camera.fieldOfView =
                    std::clamp(camera.fieldOfView, static_cast<Float>(0.01), static_cast<Float>(179.99));
                cameraChanged = true;
            }
            changes.sensor = choiceRow(
                "Sensor", camera.sensor, Sensors,
                "What sees the scene: the eye, or a device that also sees infrared or ultraviolet light and shows it "
                "in colours of its own. The same scene, other wavelengths"
            );
            const auto response = raytracer::spectral::builtInSensor(camera.sensor);
            if (response)
            {
                propertyRow("Wavelengths");
                const auto& range = response->getRange();
                ImGui::TextUnformatted(
                    (range.isThermal()
                         ? std::format("{:.0f} to {:.0f} um", range.first / Thousand, range.last() / Thousand)
                         : std::format("{:.0f} to {:.0f} nm", range.first, range.last()))
                        .c_str()
                );
            }
            const auto thermal = response && response->getTemperatures();
            if (response && response->getChannelCount() == One<ASizeT>())
            {
                changes.display |= choiceRow(
                    "Palette", camera.palette, PaletteChoices,
                    "The colours that show the sensor's one signal, from dark to bright: an intensifier's phosphor, a "
                    "camera's greys, or false colours"
                );
            }
            if (thermal)
            {
                auto& range = camera.temperatureRange;
                auto automatic = !range;
                if (row("Temperatures",
                        "What the palette's first and last colour stand for: the coldest and the warmest of the image, "
                        "so that its colours change with what is in view, or a range of its own (at first the one "
                        "shown), in which a colour stays the same temperature",
                        [&] { return ImGui::Checkbox("Automatic##value", &automatic); }))
                {
                    // the one shown now stays
                    const auto around = Float2(static_cast<Float>(-5), static_cast<Float>(20));
                    const auto air = Float2(SceneCompiler::airTemperature(model.heat, model.background));
                    range = automatic ? std::nullopt : std::optional(view.temperatures.value_or(air + around));
                    changes.display = true;
                }
                if (range)
                {
                    auto low = x(*range);
                    auto high = y(*range);
                    auto edited = dragRow("Coldest", low, 0.1f, LeastCelsius, static_cast<float>(high) - LeastDegrees,
                                          "%.1f deg C", "Colder ones show in the same colour",
                                          ImGuiSliderFlags_AlwaysClamp);
                    edited |= dragRow("Warmest", high, 0.1f, static_cast<float>(low) + LeastDegrees, FLT_MAX,
                                      "%.1f deg C", "Warmer ones show in the same colour",
                                      ImGuiSliderFlags_AlwaysClamp);
                    if (edited)
                    {
                        range = Float2(low, high);
                        changes.display = true;
                    }
                }
            }
            else
            {
                changes.display |= row("Automatic gain",
                                       "The image is brightened or dimmed until its brightest parts are white; the "
                                       "exposure counts from there",
                                       [&] { return ImGui::Checkbox("##value", &camera.automaticGain); });
            }
            if (hasDevice(camera.sensor))
            {
                changes.display |= deviceRows(camera);
                if (camera.device && isIntensifier(camera.sensor)
                    && whiteIlluminanceRow(
                        model.heat, model.background,
                        "The illuminance under which a white surface shows as white: how much light there is for the "
                        "tube to count. Dusk 10, a full moon 0.2, starlight 0.001: the less, the more the image "
                        "flickers"
                    ))
                {
                    session.commit(isDragging());
                    changes.display = true;
                }
            }
            changes.lens = lensRows(camera, model.heat.unitsPerMeter, view, changes.pickFocus);
            if (changes.sensor || changes.display || changes.lens)
            {
                // (nothing to compile)
                session.markEdited();
            }
            propertyRow("");
            if (ImGui::Button("Use current view"))
            {
                // the look-at point keeps its distance, straight ahead of the view; the sensor and its display stay
                const auto seen = cameraOfView(view.matrix, view.fieldOfView, lookAtDistance(camera));
                camera.position = seen.position;
                camera.lookAt = seen.lookAt;
                camera.fieldOfView = seen.fieldOfView;
                session.commit();
            }
            tooltip("The view (moved with WASD and right-drags) becomes the scene's camera");
            sameLineIfFits(buttonWidth("Back to it (R)"));
            if (ImGui::Button("Back to it (R)"))
            {
                changes.camera = true;
            }
            if (cameraChanged)
            {
                session.commit(isDragging());
                changes.camera = true;
            }
            ImGui::TreePop();
        }

        auto ambientChanged = false;
        auto& ambient = model.ambient;
        if (groupNode("Ambient light", ambient.backgroundShare
                                           ? std::format("{:g} of the background", *ambient.backgroundShare)
                                           : std::format("brightness {:g}", ambient.brightness),
                      ImGuiTreeNodeFlags_DefaultOpen))
        {
            constexpr auto ambientHelp =
                "Light from everywhere: the stand-in for the light other surfaces reflect where no diffuse rays gather "
                "it (Whitted ray tracing, and the further bounces at the hits of diffuse rays)";
            auto follows = ambient.backgroundShare.has_value();
            if (row("From background", std::string{ambientHelp} + ". Ticked, it is the background's radiance averaged "
                                       "over all directions (a sky's with its sun) times a share, and follows its "
                                       "changes",
                    [&] { return ImGui::Checkbox("##value", &follows); }))
            {
                ambient.backgroundShare = follows ? std::optional(One<Float>()) : std::nullopt;
                ambientChanged = true;
            }
            if (ambient.backgroundShare)
            {
                ambientChanged |= brightnessRow(
                    "Share", *ambient.backgroundShare,
                    "The factor of the background's mean radiance: 1 as if nothing hid it, less where walls do"
                );
                propertyRow("Lights", "How bright the ambient light lights a white surface: comparable with the "
                                      "lights' brightness");
                ImGui::TextUnformatted(std::format("a white surface to {:.3g}", session.ambientLight()).c_str());
            }
            else
            {
                ambientChanged |= colorRows("Colour", ambient.color, true, ambientHelp);
                ambientChanged |= brightnessRow("Brightness", ambient.brightness,
                                                "It lights a white surface to its brightness");
            }
            ImGui::TreePop();
        }

        auto backgroundChanged = false;
        auto& background = model.background;
        const auto skySummary = [&]
        {
            if (!showsAnything(background))
            {
                return std::string{"no air, black"};
            }
            const auto elevation = sunPosition(
                background.latitude, background.day, background.time, background.axialTilt, background.sun.orbit
            ).elevation;
            return std::string{background.air ? "" : "no air, "}
                + dateName(background.day, background.sun.orbit.period) + ", " + clockTime(background.time)
                + (!(background.sun.brightness > Zero<Float>()) ? ""
                       : elevation >= Zero<Float>() ? std::format(", sun at {:.0f} deg", elevation)
                                                    : ", sun down");
        };
        const auto backgroundSummary = background.kind == BackgroundKind::Color         ? colorName(background.color)
                                       : background.kind == BackgroundKind::Environment ? background.texture
                                                                                        : skySummary();
        if (revealsPortal)
        {
            ImGui::SetNextItemOpen(true);
        }
        if (groupNode("Background", backgroundSummary, ImGuiTreeNodeFlags_DefaultOpen))
        {
            backgroundChanged = choiceRow("Kind", background.kind, BackgroundKinds);
            if (backgroundChanged && background.kind == BackgroundKind::Environment && background.texture.empty())
            {
                background.texture = listedName(textures, "distorted_environment");
            }
            if (background.kind == BackgroundKind::Color)
            {
                backgroundChanged |= colorRows("Colour", background.color, false,
                                               "The radiance rays that leave the scene see; a lamp, a narrow band or a "
                                               "measured emission shows its spectrum");
                backgroundChanged |= brightnessRow(
                    "Brightness", background.brightness,
                    "The factor of the colour's radiance (a lamp's, a narrow band's or a measured emission's light has "
                    "luminance 1, as their colours)"
                );
                backgroundChanged |= row(
                    "Environment light", "Whether the colour lights the scene as an image or a sky does: by shadow "
                                         "rays (also without diffuse rays), through portals and in the fog. Else it "
                                         "lights by the diffuse and glossy rays that find it alone",
                    [&] { return ImGui::Checkbox("##value", &background.environmentLight); }
                );
                if (background.environmentLight)
                {
                    propertyRow("Lights", "How bright the background lights a white surface, without shadows: "
                                          "comparable with the lights' brightness");
                    ImGui::TextUnformatted(
                        std::format("a white surface to {:.3g}", session.environmentLight()).c_str()
                    );
                }
            }
            else if (background.kind == BackgroundKind::Sky)
            {
                backgroundChanged |= row(
                    "Air", "Whether the sky has air, which scatters the light of its suns. Without it, it is space, "
                           "or a moon's sky: black but for what stands in it, all around",
                    [&] { return ImGui::Checkbox("##value", &background.air); }
                );
                if (showsAnything(background))
                {
                    backgroundChanged |= dragRow("Latitude", background.latitude, 0.1f, -90.f, 90.f, "%.2f deg",
                                                 "Where the scene lies on the planet: degrees north of the equator, "
                                                 "negative south");
                    const auto lastDay = std::max(std::ceil(static_cast<float>(background.sun.orbit.period)), 1.f);
                    backgroundChanged |= dragRow("Day of year", background.day, 0.25f, 1.f, lastDay, "%.0f",
                                                 "The planet's place in its orbit: 1 on January 1, 172 on June 21");
                    backgroundChanged |= dragRow("Solar time", background.time, 0.01f, 0.f, 24.f, "%.2f h",
                                                 "The planet's turn: the local mean solar time in hours, 12 when the "
                                                 "mean sun culminates (a sundial differs by the equation of time, up "
                                                 "to 16 minutes)");
                    backgroundChanged |= dragRow("Axial tilt", background.axialTilt, 0.05f, 0.f, 180.f, "%.2f deg",
                                                 "The planet's axis against its orbit, which brings the seasons: the "
                                                 "Earth's 23.44; beyond 90 the planet turns against its orbit");
                    backgroundChanged |= dragRow("North", background.north, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                                                 "Where north lies in the scene, about the vertical: 0 towards -z (the "
                                                 "start camera's view), 90 towards +x");
                }
                if (background.air)
                {
                    backgroundChanged |= dragRow("Turbidity", background.turbidity, 0.02f, 1.f, 10.f, "%.2f",
                                                 "The haze: 1 a very clear sky, 10 a hazy one");
                    backgroundChanged |= colorRows(
                        "Ground", background.ground, false,
                        "The ground's albedo: it brightens the sky and fills the lower hemisphere"
                    );
                }
                // (the places before the edits: the lists' rows take them by the entries' indices)
                const auto places = celestialPlaces(background);
                backgroundChanged |= firstSunRows(background, places.suns.front());
                backgroundChanged |= sunListRows(background.suns, places);
                backgroundChanged |= bodyListRows(background.bodies, places);
                backgroundChanged |= starRows(background.stars, session.starLight());
                if (background.air)
                {
                    backgroundChanged |= dragRow(
                        "Airglow", background.airglow,
                        std::max(1e-3f, static_cast<float>(background.airglow) * 0.01f), 0.f, FLT_MAX, "%.4g",
                        "How bright the air glows by itself at night per the Earth's: brighter than all its stars "
                        "together, the brightest low above the horizon. By day nothing is seen of it; 0: none",
                        ImGuiSliderFlags_AlwaysClamp
                    );
                    backgroundChanged |= cloudListRows(background.clouds, session.throughClouds());
                }
                if (showsAnything(background))
                {
                    backgroundChanged |= brightnessRow(
                        "Brightness", background.brightness,
                        "The exposure of all of the sky: 1 shows a white surface facing up white under 100000 lux of "
                        "the sun and the sky (a clear noon with the sun overhead), so the light falls with the sun as "
                        "it does outdoors"
                    );
                }
                if (!background.air && background.stars)
                {
                    backgroundChanged |= row(
                        "Environment light", "Whether the stars light the scene as a sky with air does: by shadow "
                                             "rays, through portals and in the fog. Else they light by the diffuse and "
                                             "glossy rays that find them alone",
                        [&] { return ImGui::Checkbox("##value", &background.environmentLight); }
                    );
                }
                if (scenemodel::skyLightCount(background) > Zero<ASizeT>() || background.isEnvironmentLight())
                {
                    propertyRow("Lights", "How bright the suns, the moons and the sky light a white surface facing up, "
                                          "without shadows: comparable with the lights' brightness; and their "
                                          "illuminance");
                    const auto light = session.environmentLight();
                    ImGui::TextUnformatted(
                        (std::format("a white surface facing up to {:.3g}", light)
                         + (background.brightness > Zero<Float>()
                                ? std::format(
                                      " ({:.0f} lx)",
                                      static_cast<double>(light / background.brightness)
                                          * raytracer::SkyShader::WhiteIlluminance
                                  )
                                : std::string{}))
                            .c_str()
                    );
                }
            }
            else
            {
                backgroundChanged |= fileRow("Image", background.texture, textures);
                backgroundChanged |= choiceRow(
                    "Projection", background.projection, Projections,
                    "How the image maps the directions: env_spherical_* are mirror balls or angular maps, "
                    "env_eso_bright_night_at_paranal an all-sky fisheye, env_latitude_checker latitude-longitude"
                );
                if (background.projection == EnvironmentProjection::AllSkyFisheye)
                {
                    backgroundChanged |= dragRow("Horizon radius", background.horizonRadius, 0.002f, 0.01f, 1.f, "%.3f",
                                                 "The horizon's radius in the image, half its width is 0.5");
                }
                backgroundChanged |= dragRow("Rotation", background.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg",
                                             "The image turned: degrees about x, y and z, as objects rotate");
                backgroundChanged |= brightnessRow("Brightness", background.brightness,
                                                   "The factor of the image's radiance: 1 shows it as it is");
                propertyRow("Lights", "How bright the environment lights a white surface facing up, without shadows: "
                                      "comparable with the lights' brightness");
                ImGui::TextUnformatted(
                    std::format("a white surface facing up to {:.3g}", session.environmentLight()).c_str()
                );
            }
            if (background.isEnvironmentLight())
            {
                // a new portal at the camera's look-at point, facing +z
                PortalModel added;
                added.position = model.camera.lookAt;
                backgroundChanged |=
                    portalListRows(background.portals, added, session.selection, shownSelection, reveal);
            }
            ImGui::TreePop();
        }

        const auto fogChanged = fogListRows(model.fogs, [this](FormModel& form)
        {
            return drawForm(form, FormUse::Fog, CompiledObjectInfo{}, MaterialModel{});
        }, [&session](const ASizeT index)
        {
            return session.fogInfo(index);
        }, sensor == Sensor::Thermal, session.selection, shownSelection, reveal);
        auto heatChanged = sensor == Sensor::Thermal && drawHeat(model.heat, background);
        // (what of the scene is measured in metres: heat, the sky's air and waves)
        if (sensor == Sensor::Thermal || model.camera.lens || (background.kind == BackgroundKind::Sky && background.air)
            || std::ranges::any_of(model.objects, [](const auto& object) { return object.material.hasWaves(); }))
        {
            heatChanged |= dragRow(
                "Units per metre", model.heat.unitsPerMeter,
                std::max(1e-4f, static_cast<float>(model.heat.unitsPerMeter) * 0.01f), 1e-6f, FLT_MAX, "%.4g",
                "How large the scene is: how much air and haze is in between, where the clouds' shadows fall, how "
                "large a wind's waves on water are, how far heat gets in the objects and how wide the opening of the "
                "camera's lens is", ImGuiSliderFlags_AlwaysClamp
            );
        }
        if (ambientChanged || backgroundChanged || fogChanged || heatChanged)
        {
            session.commit(isDragging());
            changes.scene = true;
        }
        ImGui::TreePop();
        return changes;
    }

    bool SceneExplorer::itemNode(SceneSession& session, const SceneSelection& item, const std::string& label,
                                 const std::string& help, const bool reveal)
    {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        const auto selected = session.selection == item;
        auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAllColumns;
        if (selected)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }
        if (selected && reveal)
        {
            ImGui::SetNextItemOpen(true);
        }
        const auto open = ImGui::TreeNodeEx(nodeId(item.index), flags, "%s", label.c_str());
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        {
            // selected and opened by the click, without scrolling
            session.selection = item;
            shownSelection = item;
            ImGui::GetStateStorage()->SetInt(ImGui::GetItemID(), 1);
        }
        tooltip(help);
        if (selected && reveal)
        {
            ImGui::SetScrollHereY(0.25f);
        }
        return open;
    }

    bool SceneExplorer::drawLights(SceneSession& session, const bool reveal)
    {
        const auto count = session.model().lights.size();
        if (!groupNode(std::format("Lights ({})###lights", count).c_str(), "", ImGuiTreeNodeFlags_DefaultOpen))
        {
            return false;
        }
        auto changed = false;
        const auto isOpen = [&](const ASizeT index)
        {
            return (reveal && session.selection == SceneSelection{SelectionKind::Light, index})
                || ImGui::GetStateStorage()->GetInt(ImGui::GetID(nodeId(index)), 0) != 0;
        };
        drawItems(count, isOpen, [&](const ASizeT index)
        {
            const auto& light = session.model().lights[index];
            const auto label = light.name.empty() ? "light " + std::to_string(index) : light.name;
            const auto help = light.description.empty() ? label : label + "\n\n" + light.description;
            const auto open = itemNode(session, {SelectionKind::Light, index}, label, help, reveal);
            ImGui::TableSetColumnIndex(1);
            swatch(light.color, true);
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", nameOf(LightTypes, light.type));
            if (open)
            {
                changed |= drawLight(session, index);
                ImGui::TreePop();
            }
        });
        ImGui::TreePop();
        return changed;
    }

    bool SceneExplorer::drawObjects(SceneSession& session, const bool reveal)
    {
        const auto count = session.model().objects.size();
        if (!groupNode(std::format("Objects ({})###objects", count).c_str(), "", ImGuiTreeNodeFlags_DefaultOpen))
        {
            return false;
        }
        auto changed = false;
        const auto isOpen = [&](const ASizeT index)
        {
            return (reveal && session.selection == SceneSelection{SelectionKind::Object, index})
                || ImGui::GetStateStorage()->GetInt(ImGui::GetID(nodeId(index)), 0) != 0;
        };
        drawItems(count, isOpen, [&](const ASizeT index)
        {
            const auto& object = session.model().objects[index];
            const auto label = object.name.empty() ? "object " + std::to_string(index) : object.name;
            const auto help = object.description.empty() ? label : label + "\n\n" + object.description;
            const auto open = itemNode(session, {SelectionKind::Object, index}, label, help, reveal);
            ImGui::TableSetColumnIndex(1);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", formName(object.form).c_str());
            if (open)
            {
                changed |= drawObject(session, index);
                ImGui::TreePop();
            }
        });
        ImGui::TreePop();
        return changed;
    }

    bool SceneExplorer::drawLight(SceneSession& session, const ASizeT index) const
    {
        auto& light = session.edit().lights[index];
        auto changed = nameRow(light.name, "Enter renames the light");
        notesRow(session, light.description, "Saved with the scene, shown as the light's tooltip");

        const auto previous = light.type;
        if (choiceRow("Type", light.type, LightTypes))
        {
            // a directional light from where the light was, shown there
            if (light.type == LightType::Directional && previous != LightType::Directional)
            {
                light.direction = light.position;
                if (!light.anchor)
                {
                    light.anchor = light.position;
                }
            }
            // a spot aimed down from where the light was, unless it has a target
            if (light.type == LightType::Spot && allTrue(light.target == light.position))
            {
                light.target = light.position - OneY<Float3>();
            }
            if (light.type == LightType::Form)
            {
                takeForm(light, previous);
            }
            changed = true;
        }

        if (light.type == LightType::Directional)
        {
            changed |= row(
                "Direction", "Where the light comes from: the azimuth about the vertical axis (0 from the front, +z) "
                "and the elevation above the horizon", [&]
                {
                    auto angles = azimuthElevation(light.direction);
                    if (!ImGui::SliderFloat2("##value", angles.data(), -180.f, 180.f, "%.1f deg"))
                    {
                        return false;
                    }
                    angles[1] = std::clamp(angles[1], -90.f, 90.f);
                    light.direction = directionOf(angles);
                    return true;
                }
            );
            changed |= dragRow("Angular radius", light.angularRadius, 0.02f, 0.f, 20.f, "%.2f deg",
                               "The sun's is 0.27 degrees; 0 gives hard shadows");
            if (light.angularRadius > Zero<Float>())
            {
                changed |= row(
                    "Shows its disc", "A sun: its disc shows in the background, to the camera and in mirrors, as "
                                      "bright as its light spread evenly over the disc", [&]
                    {
                        return ImGui::Checkbox("##value", &light.showsDisc);
                    }
                );
            }
            constexpr auto anchorHelp = "Where it shows in the scene: Light mode draws its box and direction there, a "
                                        "click on the box picks it. It lights from its direction everywhere";
            changed |= row("Anchor", anchorHelp, [&]
            {
                auto anchored = light.anchor.has_value();
                if (!ImGui::Checkbox("##value", &anchored))
                {
                    return false;
                }
                // where the light was
                light.anchor = anchored ? std::optional(light.position) : std::nullopt;
                return true;
            });
            if (light.anchor)
            {
                changed |= dragRow("Anchor position", *light.anchor, 0.01f, -FLT_MAX, FLT_MAX, "%.3f", anchorHelp);
            }
        }
        else
        {
            changed |= dragRow("Position", light.position, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                               light.type == LightType::Spot ? "The shutter's center" : "");
        }
        if (light.type == LightType::Spot)
        {
            changed |= spotRows(light, gobos, session.lightInfo(index).gobo);
        }
        if (light.type == LightType::Photometric)
        {
            changed |= dragRow("Target", light.target, 0.01f, -FLT_MAX, FLT_MAX, "%.3f",
                               "The point it aims at (its profile's nadir): it stays where it is when the light moves");
            changed |= dragRow("Roll (deg)", light.roll, 0.5f, -FLT_MAX, FLT_MAX, "%.1f",
                               "About its axis: turns its profile's plane C = 0");
            changed |= fileRow("Profile", light.profile, profiles,
                               "An IES file of data/ies: the intensity by the direction, its brightest direction at the "
                               "brightness (less where the file's lamp dims with the light's tilt from straight down)");
            changed |= openingRows(light, session.lightInfo(index).profile);
        }

        changed |= colorRows("Colour", light.color, true);
        changed |= brightnessRow(
            "Brightness", light.brightness,
            light.type == LightType::Directional ? "How bright it lights a white surface facing it"
            : light.type == LightType::Spot
                ? "How bright its bare emitter lights a white surface facing it on its axis at the distance 1 (falling "
                  "off with the square of the distance); the hull and the shutter only take light away, resizing the "
                  "emitter keeps its light"
                : "How bright it lights a white surface facing it at the distance 1 (falling off with the square of the "
                  "distance). Lights with a shape keep the light they give when resized: only their shadows soften and "
                  "their glow dims"
        );
        changed |= gelRows(light.gel);

        if (light.type == LightType::Sphere)
        {
            changed |= dragRow("Radius", light.radius, 0.002f, FLT_MIN, FLT_MAX, "%.3f");
        }
        if (light.type == LightType::Disc || light.type == LightType::Tube)
        {
            changed |= dragRow("Radius", light.radius, 0.002f, FLT_MIN, FLT_MAX, "%.3f");
            if (light.type == LightType::Tube)
            {
                changed |= dragRow("Length", light.length, 0.005f, 0.f, FLT_MAX, "%.3f", "Along its axis, y before the rotation");
            }
            else
            {
                changed |= row("Two-sided", "Whether both sides glow, else its front: +y before the rotation",
                               [&] { return ImGui::Checkbox("##value", &light.twoSided); });
            }
            changed |= dragRow("Rotation (deg)", light.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f", "About x, then y, then z");
            changed |= fileRow("Image", light.texture.image, textures,
                               light.type == LightType::Tube
                                   ? "An image of data/textures around the tube's side (around the axis, then along "
                                     "it; the caps glow plainly), whose colours colour the light"
                                   : "An image of data/textures in the disc's square, whose colours colour the light",
                               true);
            if (!light.texture.image.empty())
            {
                changed |= lightTextureModeRow(light.texture.mode);
                changed |= lightTextureRotationRow(light.texture.rotation, light.type == LightType::Tube);
            }
            changed |= lightHoneycombRows(light.honeycomb);
            changed |= lightFalloffRow(light.falloff);
        }
        if (light.type == LightType::Form)
        {
            const auto info = session.lightInfo(index);
            if (light.form.kind == FormKind::Mesh && !info.compiled)
            {
                noteRow("Without light: its mesh wasn't found (see the log)", &ErrorColor);
            }
            changed |= drawForm(light.form, FormUse::Light, info, MaterialModel{});
            if (dragRow("Scale", light.scale, 0.002f, static_cast<float>(MinScale), FLT_MAX, "%.3f",
                        "The form's along its axes, before the rotation"))
            {
                light.scale = max(light.scale, Float3(MinScale));
                changed = true;
            }
            changed |=
                dragRow("Rotation (deg)", light.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f", "About x, then y, then z");
            changed |= fileRow("Image", light.texture.image, textures,
                               "An image of data/textures on the form by its texture coordinates (a sphere's around "
                               "its axis, a mesh file's own), repeated, whose colours colour the light",
                               true);
            if (!light.texture.image.empty())
            {
                changed |= lightTextureModeRow(light.texture.mode);
                changed |= lightTextureRotationRow(light.texture.rotation, true);
            }
            changed |= lightFalloffRow(light.falloff);
        }
        if (light.type == LightType::Box)
        {
            changed |= dragRow("Size", light.size, 0.005f, 0.f, FLT_MAX, "%.3f",
                               "0 along one axis gives a rectangle glowing from both sides");
            changed |= dragRow("Rotation (deg)", light.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f", "About x, then y, then z");
            changed |= row("Glowing faces", {}, [&]
            {
                auto toggled = false;
                for (auto face = Zero<ASizeT>(); face < FaceLabels.size(); ++face)
                {
                    if (face > Zero<ASizeT>())
                    {
                        sameLineIfFits(checkboxWidth(FaceLabels[face]));
                    }
                    const auto bit = 1u << face;
                    auto glows = (light.emittingFaces & bit) != 0u;
                    if (ImGui::Checkbox(FaceLabels[face], &glows))
                    {
                        light.emittingFaces = glows ? light.emittingFaces | bit : light.emittingFaces & ~bit;
                        toggled = true;
                    }
                }
                return toggled;
            });
            // an image per glowing face; a rectangle (no extent along the axis) has one, its positive face's where
            // that glows
            auto textured = false;
            for (auto face = Zero<ASizeT>(); face < FaceLabels.size(); ++face)
            {
                const auto glows = [&](const ASizeT each) { return (light.emittingFaces >> each & 1u) != 0u; };
                const auto flat = !(light.size[face / 2] > Zero<Float>());
                if (!glows(face) || (flat && face % 2 == 0 && glows(face + 1)))
                {
                    continue;
                }
                const auto label = std::string("Image ") + FaceLabels[face];
                changed |= fileRow(label.c_str(), light.texture.faces[face], textures,
                                   "An image of data/textures on this face, whose colours colour the light: upright "
                                   "as seen from outside (the top's as seen from above with -z up, the bottom's from "
                                   "below with +z up); a rectangle's is seen mirrored from its other side",
                                   true);
                textured |= !light.texture.faces[face].empty();
            }
            if (textured)
            {
                changed |= lightTextureModeRow(light.texture.mode);
                changed |= lightTextureRotationRow(light.texture.rotation, false);
            }
            changed |= lightHoneycombRows(light.honeycomb);
            changed |= lightFalloffRow(light.falloff);
        }

        if (sensor == Sensor::Thermal && light.type != LightType::Directional)
        {
            changed |= efficacyRow(light.efficacy, light.color);
            // (a point has no object to see, a box's and a sphere's count no faces)
            if (const auto info = session.lightInfo(index); info.compiled)
            {
                const auto celsius = info.celsius.value_or(
                    SceneCompiler::airTemperature(session.model().heat, session.model().background)
                );
                changed |= temperatureRow(
                    "Temperature", light.temperature, celsius, std::format("{:.1f} deg C (by its power)", celsius),
                    "All that a thermal camera sees of a light: its glass or its housing. Without a tick what its "
                    "power that doesn't leave it as light makes of it, spread over its surface, in the air and its wind"
                );
            }
        }

        noteRow(light.type == LightType::Directional
                    ? light.anchor ? "Light mode (3): right-drag moves its anchor along z"
                                   : "Directional lights without an anchor don't move in Light mode"
                : light.type == LightType::Spot ? "Light mode (3): right-drag moves it along z, its target stays"
                                                : "Light mode (3): right-drag moves it along z");
        if (changed)
        {
            session.commit(isDragging());
        }
        return changed;
    }

    bool SceneExplorer::drawForm(
        FormModel& form, const FormUse use, const CompiledObjectInfo& info, const MaterialModel& around,
        const std::vector<ObjectModel>* const objects, const TakePlant& takePlant, const PlantsModel* const plants,
        const StormModel* const storm
    ) const
    {
        if (!groupNode("Form", formName(form), ImGuiTreeNodeFlags_DefaultOpen))
        {
            return false;
        }
        // (with materials of its own)
        const auto ofObject = use == FormUse::Object || use == FormUse::Plant;
        auto changed = use == FormUse::Light
            ? choiceRow("Kind", form.kind, LightFormKinds, "A disc glows from its front: +y before the rotation")
            : use == FormUse::Fog
            ? choiceRow("Kind", form.kind, OperandFormKinds,
                        "The solid the fog fills: all behind a plane, a mesh only where it is closed (the log tells)")
            : use == FormUse::Plant
            ? choiceRow("Kind", form.kind, PlantFormKinds, "A tree, a mesh, a boulder: any finite form")
            : choiceRow("Kind", form.kind, FormKinds);
        if (changed)
        {
            // the new kind's proportions; the box's mapping, the mesh, the landscape, the tree and a CSG form's
            // operands (a layer's cutouts) are kept for when it is one again, a CSG node's two operands and a layer's
            // cutouts only for their kind
            auto changedForm = FormModel::of(form.kind);
            changedForm.boxMapping = form.boxMapping;
            changedForm.mesh = form.mesh;
            changedForm.fit = form.fit;
            changedForm.landscape = form.landscape;
            changedForm.tree = form.tree;
            const auto keptNode = form.operands.size() == Two<ASizeT>() && form.cutouts.empty();
            const auto keptLayer = !form.cutouts.empty();
            if (form.kind == FormKind::CSG ? keptNode : form.kind == FormKind::CSGLayer ? keptLayer
                                                                                         : keptNode || keptLayer)
            {
                changedForm.operation = form.operation;
                changedForm.operands = form.operands;
                changedForm.cutouts = form.cutouts;
            }
            form = changedForm;
            if (form.kind == FormKind::Mesh && form.mesh.empty())
            {
                form.mesh = listedName(meshes, ofObject ? "teapot" : "box_frame");
                form.fit = ofObject ? One<Float>() : Two<Float>();
            }
        }
        const auto materialRows = ofObject ? MaterialRows([this](MaterialModel& material)
        {
            const auto edited = drawMaterial(material);
            return drawPartTemperature(material) || edited;
        })
                                           : MaterialRows();
        if (ofObject || form.kind != FormKind::Box)
        {
            changed |= formRows(form, meshes, materialRows, around);
        }
        if (form.kind == FormKind::Mesh)
        {
            changed |= meshRows(form, meshes);
        }
        if (form.kind == FormKind::Landscape)
        {
            changed |= landscapeRows(form.landscape, objects, info.landscape, meshes, materialRows, around);
        }
        if (form.kind == FormKind::Tree)
        {
            changed |= treeRows(form.tree, info.tree, takePlant, plants, storm);
        }
        if (info.compiled)
        {
            if (info.faces > Zero<ASizeT>())
            {
                propertyRow("Faces");
                ImGui::TextDisabled("%zu", static_cast<size_t>(info.faces));
            }
            propertyRow("Bounds");
            if (info.infinite)
            {
                ImGui::TextDisabled("infinite");
            }
            else
            {
                ImGui::TextDisabled("from %s", rounded(info.boundsMin).c_str());
                propertyRow("");
                ImGui::TextDisabled("to %s", rounded(info.boundsMax).c_str());
            }
        }
        ImGui::TreePop();
        return changed;
    }

    bool SceneExplorer::drawObject(SceneSession& session, const ASizeT index) const
    {
        auto& [name, description, form, placement, material, meshMaterials, transform, temperature, plants, storm] =
            session.edit().objects[index];
        // one object's, not a copy of all (10000 in the Procedural scene, for each open node and frame). An object
        // added since the model was compiled last has none yet (not compiled, as one whose mesh is missing): only the
        // compiled layout's infos tell that an object is missing
        const auto info = session.objectInfo(index);
        const auto layoutCompiled = session.compiledLayout() == session.layout();

        const auto formerName = name;
        auto changed = nameRow(name, "Enter renames the object");
        if (name != formerName)
        {
            renameInLandscapes(session.edit().objects, formerName, name);
        }
        notesRow(session, description, "Saved with the scene, shown as the object's tooltip");
        if (layoutCompiled && !info.compiled)
        {
            noteRow("Not in the scene: its mesh wasn't found (see the log)", &ErrorColor);
        }

        changed |= drawForm(form, FormUse::Object, info, material, &session.edit().objects, [&](const PlantModel& plant)
        {
            material = plant.material;
            meshMaterials = plant.meshMaterials;
        });
        if (form.kind == FormKind::Landscape)
        {
            changed |= drawPlants(plants, storm, form.landscape, info.landscape);
        }

        if (groupNode("Placement", "", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const auto ground = std::ranges::any_of(session.model().objects, [](const ObjectModel& object)
            {
                return object.form.kind == FormKind::Landscape;
            });
            changed |= placementRows(placement, form, ground);
            noteRow("Object mode (2): right-drag moves it along z, left-drag scales it");
            ImGui::TreePop();
        }

        if (groupNode("Material", nameOf(MaterialTypes, material.type), ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (form.kind == FormKind::Mesh && !info.meshMaterials.empty())
            {
                noteRow("Of the facets that name none of the file's materials");
            }
            if (form.kind == FormKind::Tree)
            {
                noteRow("Of its bark");
            }
            changed |= drawMaterial(material);
            ImGui::TreePop();
        }
        changed |= drawMeshMaterials(form, meshMaterials, info.meshMaterials, info.meshMaps);

        changed |= drawTemperature(temperature);

        ImGui::SetNextItemOpen(transform != TextureTransformModel{}, ImGuiCond_Once);
        if (groupNode("Texture transform", ""))
        {
            changed |= dragRow("Scale", transform.scale, 0.01f, -FLT_MAX, FLT_MAX, "%.3f");
            changed |= dragRow("Rotation", transform.rotation, 0.5f, -FLT_MAX, FLT_MAX, "%.1f deg");
            changed |= dragRow("Translation", transform.translation, 0.005f, -FLT_MAX, FLT_MAX, "%.3f");
            ImGui::TreePop();
        }

        if (changed)
        {
            session.commit(isDragging());
        }
        return changed;
    }

    bool SceneExplorer::drawPlants(
        std::vector<PlantsModel>& plants, StormModel& storm, const LandscapeModel& landscape,
        const std::optional<CompiledLandscapeInfo>& info
    ) const
    {
        auto changed = false;
        ImGui::PushID("Plants");
        if (groupNode(std::format("Plants ({})###list", plants.size()).c_str(), "", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const auto infoOf = [&](const ASizeT index)
            {
                return info && index < info->plants.size() ? info->plants[index] : CompiledPlantsInfo{};
            };
            changed |= entryNodes<PlantsModel>(
                plants,
                [&](const ASizeT index)
                {
                    return plants[index].name.empty() ? formName(plants[index].plant.form) : plants[index].name;
                },
                [&](const ASizeT index) { return std::to_string(infoOf(index).count); },
                [&](const ASizeT index) { return drawPlantRows(plants[index], storm, infoOf(index)); }
            );
            if (std::ranges::any_of(plants, [](const PlantsModel& kind)
            {
                return kind.plant.form.kind == FormKind::Tree && kind.plant.form.tree.stems == 1;
            }))
            {
                changed |= stormRows(storm);
            }
            if (info && !plants.empty())
            {
                propertyRow("Placed", "How long it took the last time to find the places of all of them");
                ImGui::TextDisabled("in %.0f ms", 1e3 * info->plantSeconds);
            }
            propertyRow("", "Trees, bushes, stones: any finite form, many times over its ground, beside its clearings. "
                            "Each kind keeps its distance from those before it in the list");
            if (ImGui::Button("Add plants"))
            {
                // trees that suit the landscape's size, their crowns over about a third of it
                auto& added = plants.emplace_back();
                added.plant = treePreset(TreePreset::Broadleaf);
                added.name = std::format("trees {}", plants.size());
                const auto height = static_cast<Float>(0.05) * min(x(landscape.size), y(landscape.size));
                const auto crown = static_cast<Float>(0.4) * height;
                const auto size = height / added.plant.form.tree.height;
                added.leastSize = static_cast<Float>(0.7) * size;
                added.mostSize = static_cast<Float>(1.3) * size;
                added.spacing = crown;
                added.density = static_cast<Float>(0.1) / (crown * crown);
                changed = true;
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
        return changed;
    }

    bool SceneExplorer::drawPlantRows(
        PlantsModel& model, const StormModel& storm, const CompiledPlantsInfo& info
    ) const
    {
        constexpr auto AlwaysClamp = ImGuiSliderFlags_AlwaysClamp;
        auto& [form, material, meshMaterials] = model.plant;
        auto changed = nameRow(model.name, "");
        changed |= seedRow("Seed", model.seed, "Other places, sizes and turns");
        changed |= dragRow("Density", model.density, 0.002f, 0.f, FLT_MAX, "%.4f",
                           "How many there are per unit of area, seen from above, before the limits below take "
                           "some away",
                           AlwaysClamp);
        changed |= dragRow("Spacing", model.spacing, 0.005f, 0.f, FLT_MAX, "%.3f",
                           "The least distance between two of them, and to the plants before them in the list",
                           AlwaysClamp);
        Float2 sizes(model.leastSize, model.mostSize);
        if (dragRow("Size", sizes, 0.002f, FLT_MIN, FLT_MAX, "%.4f", "From the least to the most, times the form's own",
                    AlwaysClamp))
        {
            // the one that was dragged takes the other one along
            const auto least = x(sizes) != model.leastSize;
            model.leastSize = max(least ? x(sizes) : min(x(sizes), y(sizes)), static_cast<Float>(FLT_MIN));
            model.mostSize = max(least ? max(x(sizes), y(sizes)) : y(sizes), model.leastSize);
            changed = true;
        }
        if (form.kind == FormKind::Tree)
        {
            changed |= countRow("Variants", model.variants, 1, PlantsModel::MaxVariants,
                                "How many different ones grow there, by the seeds from its own on: each takes the "
                                "memory of a tree, whatever the number of plants");
            changed |= shareRow("Dead", model.dead,
                                "The share of them that have died, each at another time within the years that it takes "
                                "to rot (Condition): withered, bare, broken ones and stumps");
        }
        changed |= optionalRow("From height", model.lowest, Zero<Float>(), "no limit", 0.005f, -FLT_MAX, "%.3f",
                               "The ground's least height above the landscape's sea where they grow");
        changed |= optionalRow("Up to height", model.highest, One<Float>(), "no limit", 0.005f, -FLT_MAX, "%.3f",
                               "The ground's largest height above the landscape's sea where they grow");
        const auto slopeRow = [&](const char* const label, Float& slope, const std::string& help)
        {
            const auto edited = sliderRow(label, slope, 0.f, 90.f, "%.1f", help);
            slope = clamp(slope, Zero<Float>(), static_cast<Float>(90));
            return edited;
        };
        changed |= slopeRow("From slope (deg)", model.flattest, "The ground's least slope where they grow: 0 is level");
        changed |= slopeRow("Up to slope (deg)", model.steepest, "The ground's largest slope where they grow");
        propertyRow("Plants", "How many of them stand there, and what their meshes take");
        if (info.bytes > Zero<ASizeT>())
        {
            ImGui::TextDisabled("%zu, %.1f MB", static_cast<size_t>(info.count), static_cast<double>(info.bytes) / 1e6);
        }
        else
        {
            ImGui::TextDisabled("%zu", static_cast<size_t>(info.count));
        }
        if (info.dead + info.snapped + info.uprooted > Zero<ASizeT>())
        {
            propertyRow("Of them", "Standing dead ones, and those that the landscape's storm broke or tore out");
            ImGui::TextDisabled("%zu dead, %zu broken, %zu uprooted", static_cast<size_t>(info.dead),
                                static_cast<size_t>(info.snapped), static_cast<size_t>(info.uprooted));
            propertyRow("Meshes", "One for all trees of a variant in the same state");
            ImGui::TextDisabled("%zu", static_cast<size_t>(info.meshes));
        }
        // (its forms' own infos aren't kept)
        changed |= drawForm(form, FormUse::Plant, CompiledObjectInfo{}, material, nullptr, [&](const PlantModel& plant)
        {
            material = plant.material;
            meshMaterials = plant.meshMaterials;
        }, &model, &storm);
        if (groupNode("Material", nameOf(MaterialTypes, material.type)))
        {
            changed |= drawMaterial(material);
            ImGui::TreePop();
        }
        return drawMeshMaterials(form, meshMaterials, info.meshMaterials, {}) || changed;
    }

    bool SceneExplorer::drawMeshMaterials(
        const FormModel& form, std::vector<MeshMaterialModel>& meshMaterials,
        const std::vector<MeshMaterialModel>& fileMaterials, const std::vector<MeshMapsInfo>& meshMaps
    ) const
    {
        auto changed = false;
        if (isGenerated(form))
        {
            const std::array<std::pair<const char*, const char*>, 5> Parts{{
                {TreeModel::LeavesMaterial, "Leaves' material"},
                {TreeModel::DeadLeavesMaterial, "Withered leaves' material"},
                {TreeModel::WoodMaterial, "Broken wood's material"},
                {TreeModel::EarthMaterial, form.kind == FormKind::Tree ? "Material of the roots' earth"
                                                                       : "Material of the pits' earth"},
                {TreeModel::FungiMaterial, "Fungi's material"},
            }};
            for (const auto& [part, label] : Parts)
            {
                const auto grown = std::ranges::find(fileMaterials, part, &MeshMaterialModel::name);
                const auto own = std::ranges::find(meshMaterials, part, &MeshMaterialModel::name);
                if (grown == fileMaterials.end())
                {
                    continue;
                }
                // the generated one until it is edited
                auto material = own != meshMaterials.end() ? own->material : grown->material;
                auto edited = false;
                if (groupNode(label, nameOf(MaterialTypes, material.type)))
                {
                    edited |= drawMaterial(material);
                    edited |= drawPartTemperature(material);
                    ImGui::TreePop();
                }
                if (edited && own != meshMaterials.end())
                {
                    own->material = std::move(material);
                }
                else if (edited)
                {
                    meshMaterials.push_back({part, std::move(material)});
                }
                changed |= edited;
            }
            return changed;
        }
        // a mesh whose file has materials: those by their names, each as the file describes it or replaced
        if (form.kind == FormKind::Mesh && !fileMaterials.empty()
            && groupNode("File's materials", std::to_string(fileMaterials.size()), ImGuiTreeNodeFlags_DefaultOpen))
        {
            for (const auto& fileMaterial : fileMaterials)
            {
                auto replaced = std::ranges::find(meshMaterials, fileMaterial.name, &MeshMaterialModel::name);
                auto own = replaced != meshMaterials.end();
                const auto& shown = own ? replaced->material : fileMaterial.material;
                const auto summary = std::string(nameOf(MaterialTypes, shown.type)) + (own ? ", replaced" : "");
                if (!groupNode(fileMaterial.name.c_str(), summary))
                {
                    continue;
                }
                if (row("Replaced",
                        "A material of the scene in place of the file's, starting from what the file describes; else "
                        "as the file describes it",
                        [&] { return ImGui::Checkbox("##value", &own); }))
                {
                    if (own)
                    {
                        meshMaterials.push_back(fileMaterial);
                        replaced = std::prev(meshMaterials.end());
                    }
                    else
                    {
                        meshMaterials.erase(replaced);
                        replaced = meshMaterials.end();
                    }
                    changed = true;
                }
                if (replaced != meshMaterials.end())
                {
                    changed |= drawMaterial(replaced->material);
                    changed |= drawPartTemperature(replaced->material);
                }
                else
                {
                    // the file's own, as it reads: its values, which a tick at "Replaced" starts from
                    auto described = fileMaterial.material;
                    ImGui::BeginDisabled();
                    static_cast<void>(drawMaterial(described));
                    ImGui::EndDisabled();
                }
                // the mesh's own maps, whatever the material
                if (const auto fileIndex = static_cast<ASizeT>(&fileMaterial - fileMaterials.data());
                    fileIndex < meshMaps.size())
                {
                    const auto& maps = meshMaps[fileIndex];
                    if (!maps.cutout.empty())
                    {
                        noteRow("Cut out by " + maps.cutout + " (the mesh's shape)");
                    }
                    if (!maps.normalMap.empty())
                    {
                        noteRow("Normals bent by " + maps.normalMap + " (the mesh's shape)");
                    }
                }
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        return changed;
    }

    bool SceneExplorer::drawBeyondVisible(MaterialModel& material) const
    {
        const auto response = raytracer::spectral::builtInSensor(sensor);
        if (response && response->getTemperatures())
        {
            return drawMaterialHeat(material);
        }
        const auto overridden = material.type == MaterialType::Dielectric
            && material.channelOverride(MaterialChannel::Transmittance).has_value();
        if (!response || material.type == MaterialType::Emissive || overridden)
        {
            return false;
        }
        auto& beyond = material.beyondVisible;
        auto measured = beyond.spectrum != nullptr;
        auto changed = false;
        if (row("Beyond the visible",
                "What the sensor sees of the colour where the eye sees nothing: a picked colour goes on as it ends at "
                "the red and the violet unless a level or a measured spectrum tells otherwise",
                [&] { return ImGui::Checkbox("Measured##value", &measured); }))
        {
            beyond = {};
            if (measured)
            {
                // the first file that reaches the infrared, to start with
                for (const auto& name : spectrumFiles(SpectraDirectory))
                {
                    if (auto loaded = loadSpectrumFile(name, SpectraDirectory))
                    {
                        beyond.spectrum = std::move(*loaded);
                        if (beyond.tellsNearInfrared())
                        {
                            break;
                        }
                    }
                }
            }
            changed = true;
        }
        if (beyond.spectrum)
        {
            changed |= spectrumFileRow("Spectrum", beyond.spectrum,
                                       "A measured reflectance of data/spectra: it counts beyond 750 nm and below "
                                       "380 nm, where it reaches there");
            return changed;
        }
        const auto levelRow = [&](const char* label, std::optional<Float>& level, const char* help)
        {
            changed |= row(label, help, [&]
            {
                auto given = level.has_value();
                auto edited = ImGui::Checkbox("##given", &given);
                if (edited)
                {
                    level = given ? std::optional{Half<Float>()} : std::nullopt;
                }
                if (level)
                {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    auto shown = static_cast<float>(*level);
                    if (ImGui::SliderFloat("##value", &shown, 0.f, 1.f, "%.3f"))
                    {
                        level = std::clamp(static_cast<Float>(shown), Zero<Float>(), One<Float>());
                        edited = true;
                    }
                }
                return edited;
            });
        };
        const auto& range = response->getRange();
        if (range.last() > static_cast<Float>(700))
        {
            levelRow("Near infrared", beyond.nearInfrared,
                     "From 750 nm on: leaves 0.5 to 0.7, dyed cotton about 0.5, asphalt and black rubber 0.05 to 0.2");
        }
        if (range.first < static_cast<Float>(400))
        {
            levelRow("Ultraviolet", beyond.ultraviolet,
                     "Below 380 nm: most paints and leaves about 0.05, snow 0.9");
        }
        return changed;
    }

    bool SceneExplorer::drawMaterialHeat(MaterialModel& material) const
    {
        auto& heat = material.heat;
        const auto properties = material.heatProperties();
        auto changed = substanceRow(material);
        const auto usual = substanceProperties(material.substance()).thickness;
        const auto told = [](const Float thickness)
        {
            return thickness > Zero<Float>() ? std::format("{:.3g} mm", thickness) : std::string("solid");
        };
        changed |= optionalRow(
            "Thickness", heat.thickness, usual, told(usual) + " (the substance's)", 0.05f, 0.f,
            heat.thickness == Zero<Float>() ? "solid" : "%.3g mm",
            "How thick the substance is: a hull around nothing, or a sheet whose other side the heat gets to. The "
            "thicker, the later the surface follows what warms it, also where the object is modelled thinner. 0: "
            "solid, as thick as the object is"
        );
        // (what heat passes has no emissivity)
        if (!properties.refractionIndex)
        {
            changed |= row("Emissivity",
                           "The share of a blackbody's heat that it emits; the rest is what it reflects of the heat "
                           "around it: paint, wood, stone, skin and water 0.9 to 0.98, polished metals 0.02 to 0.1. "
                           "Without a tick its substance's",
                           [&]
                           {
                               auto given = heat.emissivity.has_value();
                               auto edited = ImGui::Checkbox("##given", &given);
                               if (edited)
                               {
                                   heat.emissivity = given ? std::optional{properties.emissivity} : std::nullopt;
                               }
                               ImGui::SameLine();
                               if (!heat.emissivity)
                               {
                                   ImGui::TextDisabled("%.2f (the substance's)",
                                                       static_cast<double>(properties.emissivity));
                                   return edited;
                               }
                               ImGui::SetNextItemWidth(-FLT_MIN);
                               auto shown = static_cast<float>(*heat.emissivity);
                               constexpr auto Flags = ImGuiSliderFlags_AlwaysClamp;
                               if (ImGui::SliderFloat("##value", &shown, 0.f, 1.f, "%.3f", Flags))
                               {
                                   heat.emissivity = static_cast<Float>(shown);
                                   edited = true;
                               }
                               return edited;
                           });
        }
        if (material.type == MaterialType::Emissive)
        {
            changed |= efficacyRow(heat.efficacy, material.color);
        }
        auto passes = heat.refractionIndex.has_value();
        if (row("Heat passes", "As through a window of germanium or a film of polyethylene; glass and water are opaque "
                "to heat", [&] { return ImGui::Checkbox("##value", &passes); }))
        {
            heat.refractionIndex = passes ? std::optional{static_cast<Float>(4)} : std::nullopt;
            changed = true;
        }
        if (heat.refractionIndex)
        {
            changed |= dragRow("Index for heat", *heat.refractionIndex, 0.01f, 0.01f, FLT_MAX, "%.2f",
                               "Germanium 4, zinc selenide 2.4, thin polyethylene film 1 (neither bends nor reflects)",
                               ImGuiSliderFlags_AlwaysClamp);
        }
        return changed;
    }

    bool SceneExplorer::drawTemperature(TemperatureModel& temperature) const
    {
        if (sensor != Sensor::Thermal)
        {
            return false;
        }
        auto changed = temperatureRow(
            "Temperature", temperature.celsius, static_cast<Float>(30), "by the light and the air",
            "What a thermal camera sees of the object, with its emissivity: held at a temperature by a heater, a body "
            "or ice, or without a tick what the air, the light it absorbs and the sky or warmer objects around "
            "make of it"
        );
        if (temperature.celsius)
        {
            changed |= optionalRow(
                "Conductance", temperature.conductance, static_cast<Float>(5), "held at it", 0.05f, 0.f,
                "%.3g W/(m2 K)",
                "Ticked, the temperature is that inside, and so much heat passes through to the surface, which settles "
                "between it and the air: 0.3 an insulated wall, 3 a double window, 20 a ceramic cup, 100 thin metal"
            );
        }
        auto patterned = temperature.pattern.has_value();
        if (row("Temperature map", "An image or noise over the surface that makes parts of it warmer: its value times "
                "the span is added to the temperature", [&] { return ImGui::Checkbox("##value", &patterned); }))
        {
            temperature.pattern =
                patterned ? std::optional{ChannelModel::noiseOf(NoiseKind::Perlin, 4)} : std::nullopt;
            changed = true;
        }
        if (temperature.pattern)
        {
            changed |= dragRow("Span", temperature.span, 0.1f, -FLT_MAX, FLT_MAX, "%.1f deg",
                               "How much warmer the surface is where the map is 1");
            if (groupNode("Map", channelText(*temperature.pattern), ImGuiTreeNodeFlags_DefaultOpen))
            {
                changed |= drawChannel(*temperature.pattern, true);
                ImGui::TreePop();
            }
        }
        return changed;
    }

    bool SceneExplorer::drawPartTemperature(MaterialModel& material) const
    {
        if (sensor != Sensor::Thermal)
        {
            return false;
        }
        auto changed = false;
        auto own = material.heat.temperature.has_value();
        if (row("Own temperature", "The parts of this material have a temperature of their own, else the object's",
                [&] { return ImGui::Checkbox("##value", &own); }))
        {
            material.heat.temperature = own ? std::optional{TemperatureModel{}} : std::nullopt;
            changed = true;
        }
        if (material.heat.temperature)
        {
            changed |= drawTemperature(*material.heat.temperature);
        }
        return changed;
    }

    bool SceneExplorer::drawHeat(HeatModel& heat, const BackgroundModel& background)
    {
        const auto space = background.kind == BackgroundKind::Sky && !background.air;
        const auto pressure = SceneCompiler::airPressure(heat, background);
        const auto hasAir = pressure > Zero<Float>();
        // (in a room without air it is what its walls have)
        const auto airCounts = hasAir || !space;
        if (!groupNode("Heat", airCounts ? std::format("air {:.1f} deg C", heat.air) : "no air",
                       ImGuiTreeNodeFlags_DefaultOpen))
        {
            return false;
        }
        auto changed = airCounts
            && dragRow("Air", heat.air, 0.1f, LeastCelsius, FLT_MAX, "%.1f deg C",
                       "The temperature of the air, the ground beyond the scene and every object that has none of its "
                       "own and that nothing warms or cools", ImGuiSliderFlags_AlwaysClamp);
        auto withoutPressure = heat;
        withoutPressure.pressure.reset();
        const auto usual = SceneCompiler::airPressure(withoutPressure, background);
        changed |= optionalRow("Air pressure", heat.pressure, usual,
                               space ? "none: space" : std::format("{:.4g} kPa (the Earth's)", usual),
                               std::max(1e-3f, static_cast<float>(heat.pressure.value_or(usual)) * 0.01f), 0.f,
                               "%.4g kPa",
                               "Thin air takes less heat from the surfaces: 101.3 kPa at the Earth's sea level, 0.6 on "
                               "Mars. In a vacuum, 0, they lose it by radiation alone, and no warm air rises");
        auto withoutSky = heat;
        withoutSky.sky.reset();
        const auto clear = SceneCompiler::skyTemperature(withoutSky, background);
        changed |= temperatureRow("Open sky", heat.sky, clear.value_or(heat.air - static_cast<Float>(40)),
                                  clear ? std::format("{:.1f} deg C ({})", *clear, space ? "space" : "clear")
                                        : "none: a room",
                                  "The sky's apparent temperature straight up: about 40 degrees below the air's when "
                                  "it is clear and dry, 10 to 20 in moist air. A sky's clouds show before it. Towards "
                                  "the horizon it is warmer. Surfaces that face it cool below the air. A room's walls "
                                  "and all around are as warm as the air. Without air it is space, near absolute zero");
        if (hasAir)
        {
            changed |= dragRow("Wind", heat.wind, 0.05f, 0.f, FLT_MAX, "%.2f m/s",
                               "It carries heat away from what is warmer than the air, and brings some to what is "
                               "colder", ImGuiSliderFlags_AlwaysClamp);
        }
        changed |= whiteIlluminanceRow(
            heat, background,
            "The illuminance under which a white surface shows as white: how much power the scene's light has, which "
            "warms what absorbs it and the lamps. A living room 50, an office 500, the sun 100000; at 0 light warms "
            "nothing"
        );
        if (background.hasAir())
        {
            changed |= dragRow("Daily range", heat.dailyRange, 0.05f, 0.f, FLT_MAX, "%.1f deg C",
                               "By how many degrees the air gets warmer from the night to the afternoon, the warmest "
                               "at 15 o'clock; the air's temperature is that of the sky's time. What keeps heat, as "
                               "stone, follows it late", ImGuiSliderFlags_AlwaysClamp);
        }
        if (hasAir)
        {
            changed |= sliderRow("Humidity", heat.humidity, 0.f, 100.f, "%.0f %%",
                                 "The water vapour in the air takes heat radiation on its way: 6 % over 100 m on a "
                                 "mild day, more the warmer and the more humid the air is");
        }
        ImGui::TreePop();
        return changed;
    }

    bool SceneExplorer::drawMaterial(MaterialModel& material) const
    {
        auto changed = false;
        if (choiceRow("Type", material.type, MaterialTypes,
                      "Matte: diffuse only. Plastic: diffuse under a clear coat. Metal: its colour reflects. "
                      "Dielectric: refracting, as glass, water and gems. Subsurface: translucent, as marble, wax "
                      "and skin. Emissive: glowing. Translucent: thin and letting light through, as leaves, paper "
                      "and lampshades"))
        {
            // dielectrics default to glass
            if (material.type == MaterialType::Dielectric && material.ior == One<Float>())
            {
                material.ior = OneHalf<Float>();
            }
            changed = true;
        }
        switch (material.type)
        {
        case MaterialType::Matte:
        case MaterialType::Plastic:
        case MaterialType::Subsurface:
        case MaterialType::Translucent: changed |= colorRows("Colour", material.color, false);
            break;
        case MaterialType::Metal:
            changed |= choiceRow(
                "Metal", material.metal, Metals,
                "A measured metal: its reflectance at every wavelength and angle from its complex refraction index "
                "(Johnson and Christy, Rakic), with the dip below Schlick's curve near grazing angles that aluminium "
                "and iron show; or one by its colour, the reflectance along the normal (F0)"
            );
            if (!material.metal)
            {
                changed |= colorRows("Reflectance (F0)", material.color, false);
            }
            break;
        case MaterialType::Emissive:
            changed |= colorRows(
                "Glow", material.color, false,
                "The radiance it shows; it lights other surfaces only through their diffuse rays and reflections. A "
                "lamp, a narrow band or a measured emission glows in its spectrum"
            );
            changed |= brightnessRow(
                "Brightness", material.brightness,
                "The factor of what it emits: of the glow's radiance (a lamp's, a narrow band's or a measured "
                "emission's light has luminance 1, as their colours) or of an overridden emittance channel"
            );
            break;
        case MaterialType::Dielectric: break;
        }
        if (material.type == MaterialType::Plastic || material.type == MaterialType::Subsurface)
        {
            if (sliderRow("Specular (F0)", material.specular, 0.f, 1.f, "%.3f",
                          "The clear coat's reflectance at normal incidence: 0.04 for most plastics"))
            {
                material.specular = std::clamp(material.specular, Zero<Float>(), One<Float>());
                changed = true;
            }
        }
        // the roughness shapes the specular lobe: no row where the material has none (a specular of 0, an index of
        // refraction of 1), unless an override gives it one
        const auto hasSpecularLobe =
            material.channelOverride(MaterialChannel::Specular) || material.channelOverride(MaterialChannel::Roughness)
            || (material.type == MaterialType::Dielectric ? material.effectiveIor() != One<Float>() || material.filmed()
                : material.type == MaterialType::Metal || material.specular > Zero<Float>() || material.partlyMetal());
        if ((material.type == MaterialType::Plastic || material.type == MaterialType::Metal
             || material.type == MaterialType::Dielectric || material.type == MaterialType::Subsurface)
            && hasSpecularLobe)
        {
            changed |= sliderRow("Roughness", material.roughness, 0.f, 1.f, "%.3f", "The GGX alpha: 0 for a mirror");
        }
        // an overridden metalness is in the channels
        if (material.type == MaterialType::Plastic && !material.channelOverride(MaterialChannel::Metalness))
        {
            if (sliderRow(
                    "Metalness", material.metalness, 0.f, 1.f, "%.3f",
                    "How much of the surface is a metal of its colour: 0 for plastic alone, 1 for the colour as "
                    "the reflectance (F0). An image in the metalness channel tells bare metal from paint and rust"
                ))
            {
                material.metalness = std::clamp(material.metalness, Zero<Float>(), One<Float>());
                changed = true;
            }
        }
        if (material.type == MaterialType::Dielectric)
        {
            // a named glass has its own index
            if (material.glass)
            {
                propertyRow("Index of refraction", "The glass's index at the d line (587.6 nm)");
                ImGui::TextDisabled("%.4f", static_cast<double>(material.effectiveIor()));
            }
            else
            {
                // with an Abbe number, the indices at which Cauchy's law keeps every visible index above 0
                auto least = 0.001f;
                auto most = FLT_MAX;
                if (material.abbeNumber > Zero<Float>())
                {
                    const auto range = raytracer::spectral::Dispersion::indexRangeOf(material.abbeNumber);
                    const auto inside = [&](const float ior)
                    {
                        return cauchyKeepsIndicesPositive(material.abbeNumber, static_cast<Float>(ior));
                    };
                    least = std::max(least, insideBound(static_cast<float>(x(range)), FLT_MAX, inside));
                    if (std::isfinite(y(range)))
                    {
                        most = insideBound(static_cast<float>(y(range)), 0.f, inside);
                    }
                }
                changed |= dragRow("Index of refraction", material.ior, 0.005f, least, most, "%.3f",
                                   "Water 1.33, glass 1.5, diamond 2.42 (at the d line, 587.6 nm, where it disperses)",
                                   ImGuiSliderFlags_AlwaysClamp);
            }
            if (auto choice = dispersionChoice(material); choiceRow(
                    "Dispersion", choice, DispersionChoices,
                    "How the index varies with the wavelength: shorter waves refract more, and a white line seen "
                    "through a prism splits into a rainbow (where the camera's, mirrors' and glossy rays pass the "
                    "material: the shadows behind it stay straight, without caustics). By its Abbe number: Cauchy's "
                    "law around the index; a named glass: its measured Sellmeier equation and its own index"
                ))
            {
                if (choice == DispersionChoice::AbbeNumber)
                {
                    // from the glass picked before, or crown glass, as far as the index allows
                    material.abbeNumber = std::max(
                        raytracer::spectral::Dispersion::abbeNumberOf(
                            material.glass.value_or(raytracer::spectral::Glass::BK7)
                        ),
                        static_cast<Float>(leastAbbeNumber(material.ior))
                    );
                    material.glass.reset();
                }
                else if (choice == DispersionChoice::None)
                {
                    material.abbeNumber = Zero<Float>();
                    material.glass.reset();
                }
                else
                {
                    material.glass = static_cast<raytracer::spectral::Glass>(
                        static_cast<int>(choice) - static_cast<int>(DispersionChoice::BK7)
                    );
                    material.ior = raytracer::spectral::Dispersion::indexOf(*material.glass);
                    material.abbeNumber = Zero<Float>();
                }
                changed = true;
            }
            if (material.glass)
            {
                propertyRow("Abbe number", "(n_d - 1) / (n_F - n_C): smaller numbers disperse more");
                ImGui::TextDisabled(
                    "%.2f", static_cast<double>(raytracer::spectral::Dispersion::abbeNumberOf(*material.glass))
                );
            }
            else if (material.abbeNumber > Zero<Float>())
            {
                changed |= dragRow(
                    "Abbe number", material.abbeNumber, 0.1f, leastAbbeNumber(material.ior), FLT_MAX, "%.2f",
                    "(n_d - 1) / (n_F - n_C): smaller numbers disperse more (crown glass 64, flint 36, diamond 55, "
                    "water 56), down to where an index of the visible range would fall to 0 (0.22 for an index of 1.5)",
                    ImGuiSliderFlags_AlwaysClamp
                );
            }
            changed |= dragRow(
                "Film thickness", material.filmThickness, 1.f, 0.f, FLT_MAX, "%.0f nm",
                "A thin film on the surface, whose two sides' light interferes: colours by its thickness and the angle "
                "(0: none; a few hundred nm: clear colours; above 1000 nm: pale pinks and greens). The film channel's "
                "values multiply it: an image or noise gives bands",
                ImGuiSliderFlags_AlwaysClamp
            );
            if (material.filmed())
            {
                changed |= dragRow(
                    "Film's index", material.filmIor, 0.005f, 0.001f, FLT_MAX, "%.3f",
                    "The film's index of refraction: soap water 1.33 (a bubble: an object of the index 1), oil 1.45 to "
                    "1.5. An index that one of the surface's sides has doesn't show",
                    ImGuiSliderFlags_AlwaysClamp
                );
            }
            changed |= colorRows(
                "Absorption colour", material.absorptionColor, false,
                "The colour white light has after the absorption distance inside (white: clear)"
            );
            // white takes nothing away, over any distance, but beyond the visible it may
            if (material.absorbs() || material.beyondVisibleChannel())
            {
                changed |= dragRow(
                    "Absorption distance", material.absorptionDistance, 0.05f, FLT_MIN, FLT_MAX, "%.3f",
                    "How far the light travels inside until it has the absorption colour, in scene units (larger: "
                    "clearer)"
                );
            }
        }

        if (material.type == MaterialType::Translucent)
        {
            auto twoSided = material.transmitted.has_value();
            if (row("Transmitted colour",
                    "A colour of its own for what passes to the surface's other side; the colour is then what it "
                    "reflects. A leaf against the light is yellow-green, from above dark green (measured leaves: the "
                    "leaf spectra, one for each). Both together can't be more than all the light",
                    [&] { return ImGui::Checkbox("##value", &twoSided); }))
            {
                // (starts as what the translucency lets through of the colour: the same look)
                material.transmitted =
                    twoSided ? std::optional(Color{
                                   ColorSpace::LinearSRGB,
                                   toLinearSRGB(material.color) * Float3(material.translucency)
                               })
                             : std::nullopt;
                changed = true;
            }
            if (material.transmitted)
            {
                changed |= colorRows("Transmitted", *material.transmitted, false);
            }
            // (a transmitted colour takes its place)
            else if (sliderRow("Translucency", material.translucency, 0.f, 1.f, "%.3f",
                               "The share of the diffuse light that passes to the surface's other side: 0 for matte"))
            {
                material.translucency = std::clamp(material.translucency, Zero<Float>(), One<Float>());
                changed = true;
            }
            if (sliderRow("Sheen", material.sheen, 0.f, 1.f, "%.3f",
                          "A gloss on both sides, as a leaf's wax: its reflectance along the normal (F0; 0.04 for a "
                          "leaf), 0 for none"))
            {
                material.sheen = std::clamp(material.sheen, Zero<Float>(), One<Float>());
                changed = true;
            }
            if (material.glossy())
            {
                changed |= sliderRow("Roughness", material.roughness, 0.f, 1.f, "%.3f",
                                     "The gloss's GGX alpha: 0 for a mirror, 0.3 to 0.5 for leaves");
            }
        }
        if (material.type == MaterialType::Dielectric)
        {
            if (sliderRow("Cloudiness", material.cloudiness, 0.f, 1.f, "%.3f",
                          "Milk glass: the share of what the surface lets pass that its colour diffuses, spread by "
                          "the scattering distance (0: clear)"))
            {
                material.cloudiness = std::clamp(material.cloudiness, Zero<Float>(), One<Float>());
                changed = true;
            }
            if (material.cloudiness > Zero<Float>())
            {
                changed |= colorRows("Colour", material.color, false);
            }
        }

        if (material.scatters())
        {
            changed |= dragRow(
                "Scattering distance", material.scatteringDistance, 0.005f, 0.f, FLT_MAX, "%.3f",
                "How far the light travels inside between two scatterings, in scene units (larger: softer, more "
                "translucent; 0: none)"
            );
            // nothing to tint without a distance
            if (material.scatteringDistance > Zero<Float>())
            {
                changed |= colorRows(
                    "Scattering tint", material.scatteringTint, false,
                    "Which light travels farthest: skin and wax scatter red the farthest"
                );
            }
        }
        // how the scattering distance spreads the light: the type's, or an override's lengths
        if (material.scatters() || material.channelOverride(MaterialChannel::Subsurface))
        {
            changed |= choiceRow(
                "Scattering method", material.subsurfaceMethod, ScatteringMethods,
                "Profile: by the distance along the surface, little noise, but as if the object were flat and thick "
                "everywhere. Random walk: through the object, right for any shape, light passes through thin parts, "
                "more noise"
            );
            // the profile has no phase function: the row only with the random walk
            if (material.subsurfaceMethod == ScatteringMethod::RandomWalk
                && sliderRow("Anisotropy", material.anisotropy, -1.f, 1.f, "%.3f",
                             "A random walk's scattering: forwards above 0 (only on at 1), backwards below, evenly "
                             "at 0"))
            {
                material.anisotropy =
                    std::clamp(material.anisotropy, -MaterialModel::MaxAnisotropy, MaterialModel::MaxAnisotropy);
                changed = true;
            }
        }

        changed |= drawBeyondVisible(material);
        auto wavy = material.wavy();
        if (row("Water waves", "The waves that a wind raises on water, on what faces up, in the scene's metres (Units "
                "per metre). They are bumps: the light falls as if the surface rose "
                "and fell, and from afar, where they are finer than a pixel, as on a rough one",
                [&] { return ImGui::Checkbox("##value", &wavy); }))
        {
            auto& bumps = material.channelOverride(MaterialChannel::Bump);
            bumps = wavy ? std::optional(ChannelModel::wavesOf({})) : std::nullopt;
            changed = true;
        }
        if (material.wavy())
        {
            changed |= wavesRows(material.channelOverride(MaterialChannel::Bump)->waves);
        }
        else
        {
            changed |= dragRow(
                "Bump height", material.bumpHeight,
                std::max(5e-5f, std::abs(static_cast<float>(material.bumpHeight)) * 0.01f), 0.f, 0.f, "%.4g",
                "How high the bump channel's 1 lies above its 0, in scene units (0: no bumps): the light falls as if "
                "the surface rose and fell, its outline stays smooth. Below 0 the hills are hollows, ridges cracks. "
                "The bumps are a noise, unless the channel is overridden by an image, layers or others"
            );
        }

        // open where the type's channels are overridden
        const auto hasOverrides = std::ranges::any_of(
            material.channels, [](const auto& channel) { return channel.has_value(); }
        );
        ImGui::SetNextItemOpen(hasOverrides, ImGuiCond_Once);
        if (groupNode("Channels", hasOverrides ? "overridden" : "the type's"))
        {
            for (auto index = Zero<ASizeT>(); index < MaterialChannelCount; ++index)
            {
                const auto channel = static_cast<MaterialChannel>(index);
                // the film's thickness has no film to vary, the bumps no height, the metalness no colour under a coat
                if ((channel == MaterialChannel::Film && !material.filmed())
                    || (channel == MaterialChannel::Bump && !material.wavy() && material.bumpHeight == Zero<Float>())
                    || (channel == MaterialChannel::Metalness && material.type != MaterialType::Plastic))
                {
                    continue;
                }
                auto& overridden = material.channelOverride(channel);
                if (const auto summary = channelText(overridden ? *overridden : material.typeChannel(channel));
                    !groupNode(ChannelNames[index], overridden ? summary : summary + " (the type's)"))
                {
                    continue;
                }
                if (overridden)
                {
                    changed |= drawChannel(
                        *overridden,
                        channel == MaterialChannel::Roughness || channel == MaterialChannel::Film
                            || channel == MaterialChannel::Metalness || channel == MaterialChannel::Bump
                    );
                    propertyRow("");
                    if (ImGui::Button("Use the type's"))
                    {
                        overridden.reset();
                        changed = true;
                    }
                }
                else
                {
                    propertyRow("");
                    if (ImGui::Button("Override"))
                    {
                        overridden = material.typeChannel(channel);
                        changed = true;
                    }
                    tooltip("Replace the type's value: by another constant, a texture, noise, the surface normals, a "
                        "product of them or layers by height, slope and patches");
                }
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        return changed;
    }

    bool SceneExplorer::drawChannel(ChannelModel& channel, const bool scalar) const
    {
        auto changed = false;
        const auto previous = channel.kind;
        if (choiceRow("Kind", channel.kind, ChannelKinds))
        {
            changed = true;
            if (channel.kind == ChannelKind::Texture && channel.texture.empty())
            {
                channel.texture = listedName(textures, "marble");
            }
            if (channel.kind == ChannelKind::Product && channel.factors.empty())
            {
                // the channel as it was, times white: a start to multiply
                auto first = channel;
                first.kind = previous;
                channel.factors = {first, ChannelModel::constant(Color::grey(One<Float>()))};
            }
            if (channel.kind == ChannelKind::Layers && channel.layers.empty())
            {
                // the channel as it was, and on the level parts white: a start to place
                auto lowest = channel;
                lowest.kind = previous;
                lowest.place = {};
                auto level = ChannelModel::constant(Color::grey(One<Float>()));
                level.place.steepest = static_cast<Float>(30);
                level.place.slopeBlend = static_cast<Float>(10);
                channel.layers = {std::move(lowest), std::move(level)};
            }
        }

        switch (channel.kind)
        {
        case ChannelKind::Constant:
            if (scalar && isGrey(channel.color))
            {
                if (auto value = channel.color.values[0]; sliderRow("Value", value, 0.f, 1.f, "%.3f"))
                {
                    channel.color = Color::grey(value);
                    changed = true;
                }
            }
            else
            {
                changed |= colorRows("Value", channel.color, false);
            }
            break;

        case ChannelKind::Texture:
            changed |= fileRow("Image", channel.texture, textures);
            changed |= row("Linear", "The image's values as they are, not decoded from sRGB (data: roughness, normals)",
                           [&] { return ImGui::Checkbox("##value", &channel.linear); });
            changed |= choiceRow("Wrap", channel.wrap, TextureWraps);
            changed |= choiceRow("Channel", channel.imageChannel, ImageChannels);
            break;

        case ChannelKind::Noise:
            changed |= choiceRow("Noise", channel.noise, NoiseKinds);
            changed |= row("Octaves", {}, [&] { return ImGui::SliderInt("##value", &channel.octaves, 1, 8); });
            changed |= seedRow("Seed", channel.seed, "Another pattern of the noise");
            break;

        case ChannelKind::SolidNoise: changed |= solidNoiseRows(channel.solidNoise);
            break;

        case ChannelKind::Waves: changed |= wavesRows(channel.waves);
            break;

        case ChannelKind::Normals: noteRow("The surface normal as a colour");
            break;

        case ChannelKind::Product:
            {
                std::optional<ASizeT> removed;
                for (auto index = Zero<ASizeT>(); index < channel.factors.size(); ++index)
                {
                    auto& factor = channel.factors[index];
                    ImGui::PushID(static_cast<int>(index));
                    const auto label = "Factor " + std::to_string(index + 1);
                    if (groupNode(label.c_str(), channelText(factor), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        changed |= drawChannel(factor, scalar);
                        if (channel.factors.size() > ASizeT{1})
                        {
                            propertyRow("");
                            if (ImGui::Button("Remove factor"))
                            {
                                removed = index;
                            }
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removed)
                {
                    channel.factors.erase(channel.factors.begin() + static_cast<std::ptrdiff_t>(*removed));
                    changed = true;
                }
                propertyRow("");
                if (ImGui::Button("Add factor"))
                {
                    channel.factors.push_back(ChannelModel::constant(Color::grey(One<Float>())));
                    changed = true;
                }
                break;
            }

        case ChannelKind::Layers:
            {
                std::optional<ASizeT> removed;
                std::optional<ASizeT> raised;
                // the uppermost first, as they lie
                for (auto index = channel.layers.size(); index-- > Zero<ASizeT>();)
                {
                    auto& layer = channel.layers[index];
                    ImGui::PushID(static_cast<int>(index));
                    const auto label = index == Zero<ASizeT>() ? "Below" : "Layer " + std::to_string(index);
                    if (groupNode(label.c_str(), channelText(layer), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        // the channel's own rows first, then where it lies: apart, as both may have a seed
                        ImGui::PushID("channel");
                        changed |= drawChannel(layer, scalar);
                        ImGui::PopID();
                        if (index > Zero<ASizeT>())
                        {
                            ImGui::PushID("place");
                            changed |= layerPlaceRows(layer.place);
                            ImGui::PopID();
                        }
                        propertyRow("");
                        const auto uppermost = index + One<ASizeT>() == channel.layers.size();
                        if (!uppermost && ImGui::Button("Raise"))
                        {
                            raised = index;
                        }
                        if (!uppermost)
                        {
                            ImGui::SameLine();
                        }
                        if (channel.layers.size() > ASizeT{1} && ImGui::Button("Remove layer"))
                        {
                            removed = index;
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (raised)
                {
                    // the places stay with their channels but for the lowest one's, which has none
                    std::swap(channel.layers[*raised], channel.layers[*raised + One<ASizeT>()]);
                    channel.layers.front().place = {};
                    changed = true;
                }
                if (removed)
                {
                    channel.layers.erase(channel.layers.begin() + static_cast<std::ptrdiff_t>(*removed));
                    channel.layers.front().place = {};
                    changed = true;
                }
                propertyRow("");
                if (ImGui::Button("Add layer"))
                {
                    channel.layers.push_back(ChannelModel::constant(Color::grey(One<Float>())));
                    changed = true;
                }
                break;
            }
        }
        return changed;
    }
}
