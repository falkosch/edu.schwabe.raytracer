#include "scenemodel/scene_json.h"
#include "../stdafx.h"

#include "scenemodel/Named.h"
#include "scenemodel/celsius.h"
#include "scenemodel/device_compilation.h"
#include "scenemodel/form_compilation.h"
#include "scenemodel/sensor_names.h"
#include "scenemodel/spectrum_file.h"

#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>

// vcpkg builds Boost.JSON with MSVC, whose default memory resource is a union (holder); clang-cl reads the headers with
// [[clang::no_destroy]] and declares it as the class itself, which the library doesn't define. Without the attribute,
// clang-cl declares it as the library defines it.
#include <boost/json/detail/config.hpp>
#ifdef __clang__
#undef BOOST_JSON_NO_DESTROY
#endif
#include <boost/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <initializer_list>
#include <map>
#include <tuple>

namespace scenemodel
{
    namespace json = boost::json;

    namespace
    {
        [[nodiscard]] std::string_view view(const json::string_view value) noexcept
        {
            return {value.data(), value.size()};
        }

        [[nodiscard]] json::string text(const std::string_view value)
        {
            return json::string{json::string_view{value.data(), value.size()}};
        }

        // ---- names of the enumerations in scene files

        constexpr std::array LightTypes{
            Named{LightType::Point, "point"}, Named{LightType::Sphere, "sphere"}, Named{LightType::Box, "box"},
            Named{LightType::Directional, "directional"}, Named{LightType::Spot, "spot"}, Named{LightType::Disc, "disc"},
            Named{LightType::Tube, "tube"}, Named{LightType::Form, "form"},
            Named{LightType::Photometric, "photometric"},
        };

        constexpr std::array SpotShapes{Named{SpotOutlineShape::Disc, "disc"}, Named{SpotOutlineShape::Rectangle, "rectangle"}};
        // a photometric light's opening where it has one (a point without the key)
        constexpr std::array OpeningShapes{
            Named{PhotometricOpeningKind::Profile, "profile"}, Named{PhotometricOpeningKind::Rectangle, "rectangle"},
            Named{PhotometricOpeningKind::Ellipse, "ellipse"},
            Named{PhotometricOpeningKind::Ellipsoid, "ellipsoid"},
        };

        constexpr std::array GoboPlanes{Named{GoboPlane::Gate, "gate"}, Named{GoboPlane::Shutter, "shutter"}};
        constexpr std::array LightTextureModes{
            Named{LightTextureMode::Distribute, "distribute"}, Named{LightTextureMode::Filter, "filter"}
        };
        constexpr std::array SpotFilters{
            Named{SpotFilter::Passthrough, "passthrough"}, Named{SpotFilter::Honeycomb, "honeycomb"},
        };

        constexpr std::array ClearingShapes{
            Named{ClearingShape::Rectangle, "rectangle"}, Named{ClearingShape::Disc, "disc"},
            Named{ClearingShape::Outline, "outline"}, Named{ClearingShape::Objects, "objects"},
        };

        constexpr std::array FormKinds{
            Named{FormKind::Sphere, "sphere"}, Named{FormKind::Box, "box"}, Named{FormKind::Plane, "plane"},
            Named{FormKind::Disc, "disc"}, Named{FormKind::Cylinder, "cylinder"}, Named{FormKind::Cone, "cone"},
            Named{FormKind::Capsule, "capsule"}, Named{FormKind::RoundCone, "round-cone"},
            Named{FormKind::RoundBox, "round-box"}, Named{FormKind::RoundedCylinder, "rounded-cylinder"},
            Named{FormKind::Torus, "torus"}, Named{FormKind::CappedTorus, "capped-torus"},
            Named{FormKind::Link, "link"}, Named{FormKind::Pyramid, "pyramid"}, Named{FormKind::Wedge, "wedge"},
            Named{FormKind::TriangularPrism, "triangular-prism"}, Named{FormKind::HexagonalPrism, "hexagonal-prism"},
            Named{FormKind::Octahedron, "octahedron"}, Named{FormKind::QuarticSphere, "quartic-sphere"},
            Named{FormKind::Goursat, "goursat"}, Named{FormKind::Lathe, "lathe"}, Named{FormKind::Mesh, "mesh"},
            Named{FormKind::CSG, "csg"},
            Named{FormKind::CSGLayer, "csg-layer"},
            Named{FormKind::TubePath, "tube-path"},
            Named{FormKind::Landscape, "landscape"},
            Named{FormKind::Tree, "tree"},
        };

        constexpr std::array CrownShapes{
            Named{raytracer::CrownShape::Cone, "cone"}, Named{raytracer::CrownShape::Sphere, "sphere"},
            Named{raytracer::CrownShape::Hemisphere, "hemisphere"}, Named{raytracer::CrownShape::Cylinder, "cylinder"},
            Named{raytracer::CrownShape::TaperedCylinder, "tapered-cylinder"},
            Named{raytracer::CrownShape::Flame, "flame"}, Named{raytracer::CrownShape::InverseCone, "inverse-cone"},
            Named{raytracer::CrownShape::BluntFlame, "blunt-flame"},
        };
        constexpr std::array BranchArrangements{
            Named{raytracer::BranchArrangement::Around, "around"}, Named{raytracer::BranchArrangement::Flat, "flat"},
        };
        constexpr std::array LeafShapes{
            Named{raytracer::LeafShape::Oval, "oval"}, Named{raytracer::LeafShape::Lobed, "lobed"},
            Named{raytracer::LeafShape::Needle, "needle"},
        };

        constexpr std::array CSGOperations{
            Named{raytracer::CSGOperation::Union, "union"},
            Named{raytracer::CSGOperation::Intersection, "intersection"},
            Named{raytracer::CSGOperation::Difference, "difference"},
        };

        constexpr std::array BoxMappings{
            Named{raytracer::BoxTextureMapping::PerFace, "per-face"},
            Named{raytracer::BoxTextureMapping::Spherical, "spherical"},
        };

        constexpr std::array Anchors{Named{Anchor::Center, "center"}, Named{Anchor::Bottom, "bottom"},
                                     Named{Anchor::Ground, "ground"}};

        constexpr std::array MaterialTypes{
            Named{MaterialType::Matte, "matte"}, Named{MaterialType::Plastic, "plastic"},
            Named{MaterialType::Metal, "metal"}, Named{MaterialType::Dielectric, "dielectric"},
            Named{MaterialType::Subsurface, "subsurface"}, Named{MaterialType::Emissive, "emissive"},
            Named{MaterialType::Translucent, "translucent"},
        };

        // The measured metals in their order (raytracer::spectral::Metal)
        using raytracer::spectral::Metal;
        constexpr std::array Metals{
            Named{Metal::Cu, "copper"}, Named{Metal::Au, "gold"}, Named{Metal::Al, "aluminium"},
            Named{Metal::Fe, "iron"}, Named{Metal::Ag, "silver"},
        };

        // The named glasses in their order (raytracer::spectral::Glass)
        using raytracer::spectral::Glass;
        constexpr std::array Glasses{
            Named{Glass::BK7, "bk7"}, Named{Glass::F2, "f2"}, Named{Glass::SF11, "sf11"}, Named{Glass::Water, "water"},
            Named{Glass::Diamond, "diamond"},
        };

        constexpr std::array Substances{
            Named{Substance::Plaster, "plaster"}, Named{Substance::Concrete, "concrete"},
            Named{Substance::Stone, "stone"}, Named{Substance::Marble, "marble"}, Named{Substance::Brick, "brick"},
            Named{Substance::Asphalt, "asphalt"}, Named{Substance::Soil, "soil"}, Named{Substance::Sand, "sand"},
            Named{Substance::Ceramic, "ceramic"}, Named{Substance::Glass, "glass"}, Named{Substance::Wood, "wood"},
            Named{Substance::Paper, "paper"}, Named{Substance::Textile, "textile"}, Named{Substance::Foam, "foam"},
            Named{Substance::Plastic, "plastic"}, Named{Substance::Rubber, "rubber"}, Named{Substance::Skin, "skin"},
            Named{Substance::Leaf, "leaf"}, Named{Substance::Water, "water"}, Named{Substance::Ice, "ice"},
            Named{Substance::Snow, "snow"}, Named{Substance::Steel, "steel"},
            Named{Substance::StainlessSteel, "stainless-steel"}, Named{Substance::Aluminium, "aluminium"},
            Named{Substance::Copper, "copper"}, Named{Substance::Brass, "brass"}, Named{Substance::Silver, "silver"},
            Named{Substance::Gold, "gold"},
        };

        constexpr std::array ScatteringMethods{
            Named{ScatteringMethod::Profile, "profile"}, Named{ScatteringMethod::RandomWalk, "randomWalk"},
        };

        constexpr std::array MaterialChannels{
            Named{MaterialChannel::Diffusion, "diffusion"}, Named{MaterialChannel::Reflectance, "reflectance"},
            Named{MaterialChannel::Specular, "specular"}, Named{MaterialChannel::Roughness, "roughness"},
            Named{MaterialChannel::Transmittance, "transmittance"}, Named{MaterialChannel::Emittance, "emittance"},
            Named{MaterialChannel::Subsurface, "subsurface"}, Named{MaterialChannel::Translucency, "translucency"},
            Named{MaterialChannel::Film, "film"}, Named{MaterialChannel::Metalness, "metalness"},
            Named{MaterialChannel::Bump, "bump"},
        };

        constexpr std::array NoiseKinds{Named{NoiseKind::Perlin, "perlin"}, Named{NoiseKind::Simplex, "simplex"}};

        // The largest slope of a layer's place, in degrees: a ceiling's
        constexpr auto LargestSlope = static_cast<Float>(180);

        using raytracer::NoiseShape;
        constexpr std::array NoiseShapes{Named{NoiseShape::Smooth, "smooth"}, Named{NoiseShape::Ridged, "ridged"}};

        constexpr std::array TextureWraps{
            Named{raytracer::TextureWrap::Repeat, "repeat"}, Named{raytracer::TextureWrap::ClampV, "clamp-v"},
            Named{raytracer::TextureWrap::Clamp, "clamp"},
        };

        // a texture channel's one channel; "color", all of them, isn't written
        constexpr std::array ImageChannels{
            Named{raytracer::ImageChannel::All, "color"}, Named{raytracer::ImageChannel::Red, "red"},
            Named{raytracer::ImageChannel::Green, "green"}, Named{raytracer::ImageChannel::Blue, "blue"},
        };

        constexpr std::array Projections{
            Named{raytracer::EnvironmentProjection::FisheyeDome, "fisheye-dome"},
            Named{raytracer::EnvironmentProjection::MirrorBall, "mirror-ball"},
            Named{raytracer::EnvironmentProjection::AngularMap, "angular-map"},
            Named{raytracer::EnvironmentProjection::LatitudeLongitude, "latitude-longitude"},
            Named{raytracer::EnvironmentProjection::AllSkyFisheye, "all-sky-fisheye"},
        };

        constexpr std::array OrbitCenters{
            Named{OrbitCenter::Planet, "planet"},
            Named{OrbitCenter::Sun, "sun"},
        };

        constexpr std::array SurfaceKinds{
            Named{raytracer::sky::SurfaceKind::Rock, "rock"},
            Named{raytracer::sky::SurfaceKind::Gas, "gas"},
        };

        constexpr std::array CloudKinds{
            Named{raytracer::sky::CloudKind::Cumulus, "cumulus"},
            Named{raytracer::sky::CloudKind::Stratocumulus, "stratocumulus"},
            Named{raytracer::sky::CloudKind::Altocumulus, "altocumulus"},
            Named{raytracer::sky::CloudKind::Cirrus, "cirrus"},
            Named{raytracer::sky::CloudKind::Cumulonimbus, "cumulonimbus"},
        };

        constexpr std::array FogShapes{
            Named{raytracer::FogShape::Everywhere, "everywhere"},
            Named{raytracer::FogShape::Box, "box"},
            Named{raytracer::FogShape::Ellipsoid, "ellipsoid"},
            Named{raytracer::FogShape::Form, "form"},
        };

        // The palettes in their order (raytracer::color::Palette)
        using raytracer::color::Palette;
        constexpr std::array Palettes{
            Named{Palette::WhiteHot, "white-hot"}, Named{Palette::BlackHot, "black-hot"},
            Named{Palette::GreenPhosphor, "green-phosphor"}, Named{Palette::WhitePhosphor, "white-phosphor"},
            Named{Palette::Iron, "iron"}, Named{Palette::Rainbow, "rainbow"},
        };
        static_assert(Palettes.size() == raytracer::color::Palettes);

        constexpr std::array Illuminants{Named{ColorSpace::D65, "D65"}, Named{ColorSpace::IlluminantA, "A"}};

        // The lamps in their order (raytracer::spectral::Lamp)
        using raytracer::spectral::Lamp;
        constexpr std::array Lamps{
            Named{Lamp::Sodium, "sodium"}, Named{Lamp::Mercury, "mercury"}, Named{Lamp::Neon, "neon"},
            Named{Lamp::F1, "F1"}, Named{Lamp::F2, "F2"}, Named{Lamp::F3, "F3"}, Named{Lamp::F4, "F4"},
            Named{Lamp::F5, "F5"}, Named{Lamp::F6, "F6"}, Named{Lamp::F7, "F7"}, Named{Lamp::F8, "F8"},
            Named{Lamp::F9, "F9"}, Named{Lamp::F10, "F10"}, Named{Lamp::F11, "F11"}, Named{Lamp::F12, "F12"},
            Named{Lamp::FL3_1, "FL3.1"}, Named{Lamp::FL3_2, "FL3.2"}, Named{Lamp::FL3_3, "FL3.3"},
            Named{Lamp::FL3_4, "FL3.4"}, Named{Lamp::FL3_5, "FL3.5"}, Named{Lamp::FL3_6, "FL3.6"},
            Named{Lamp::FL3_7, "FL3.7"}, Named{Lamp::FL3_8, "FL3.8"}, Named{Lamp::FL3_9, "FL3.9"},
            Named{Lamp::FL3_10, "FL3.10"}, Named{Lamp::FL3_11, "FL3.11"}, Named{Lamp::FL3_12, "FL3.12"},
            Named{Lamp::FL3_13, "FL3.13"}, Named{Lamp::FL3_14, "FL3.14"}, Named{Lamp::FL3_15, "FL3.15"},
            Named{Lamp::HP1, "HP1"}, Named{Lamp::HP2, "HP2"}, Named{Lamp::HP3, "HP3"}, Named{Lamp::HP4, "HP4"},
            Named{Lamp::HP5, "HP5"}, Named{Lamp::LED_B1, "LED-B1"}, Named{Lamp::LED_B2, "LED-B2"},
            Named{Lamp::LED_B3, "LED-B3"}, Named{Lamp::LED_B4, "LED-B4"}, Named{Lamp::LED_B5, "LED-B5"},
            Named{Lamp::LED_BH1, "LED-BH1"}, Named{Lamp::LED_RGB1, "LED-RGB1"}, Named{Lamp::LED_V1, "LED-V1"},
            Named{Lamp::LED_V2, "LED-V2"},
        };
        static_assert(Lamps.size() == raytracer::spectral::LampCount);

        // The faces of box lights: axis and side, in LightModel::faceBit's order
        constexpr std::array<std::string_view, 6> FaceNames{"-x", "+x", "-y", "+y", "-z", "+z"};

        template <typename Enum, ASizeT Count>
        [[nodiscard]] json::string nameOf(const std::array<Named<Enum>, Count>& names, const Enum value)
        {
            const auto found = std::ranges::find(names, value, &Named<Enum>::value);
            return text(found != names.end() ? found->name : names.front().name);
        }

        [[nodiscard]] std::string listed(const std::initializer_list<std::string_view> names)
        {
            std::string text;
            auto index = Zero<ASizeT>();
            for (const auto name : names)
            {
                if (index > Zero<ASizeT>())
                {
                    text += index + One<ASizeT>() == names.size() ? " or " : ", ";
                }
                text += "'" + std::string{name} + "'";
                ++index;
            }
            return text;
        }

        template <typename Enum, ASizeT Count>
        [[nodiscard]] std::string listed(const std::array<Named<Enum>, Count>& names)
        {
            std::vector<std::string_view> list;
            for (const auto& named : names)
            {
                list.push_back(named.name);
            }
            std::string text;
            for (auto index = Zero<ASizeT>(); index < list.size(); ++index)
            {
                if (index > Zero<ASizeT>())
                {
                    text += index + One<ASizeT>() == list.size() ? " or " : ", ";
                }
                text += "'" + std::string{list[index]} + "'";
            }
            return text;
        }

        // ---- reading

        // Reads the model from parsed JSON. It keeps the first error with its place (the path of keys and indices to
        // it) and carries on with defaults, so that readers need not check every step.
        class Reader
        {
            std::vector<std::string> path;

            class Scope
            {
                Reader& reader;

            public:
                Scope(Reader& readerIn, std::string segment) : reader(readerIn)
                {
                    reader.path.push_back(std::move(segment));
                }

                ~Scope()
                {
                    reader.path.pop_back();
                }

                Scope(const Scope&) = delete;
                Scope& operator=(const Scope&) = delete;
            };

            [[nodiscard]] std::string location() const
            {
                std::string text;
                for (const auto& segment : path)
                {
                    if (!text.empty() && !segment.starts_with('['))
                    {
                        text += '.';
                    }
                    text += segment;
                }
                return text.empty() ? text : text + ": ";
            }

            template <typename Read>
            void field(const json::object& object, const std::string_view key, Read&& read)
            {
                if (const auto* value = object.if_contains(key))
                {
                    Scope scope{*this, std::string{key}};
                    read(*value);
                }
            }

            template <typename Read>
            void elements(const json::array& array, Read&& read)
            {
                for (auto index = Zero<ASizeT>(); index < array.size(); ++index)
                {
                    Scope scope{*this, "[" + std::to_string(index) + "]"};
                    read(array[index]);
                }
            }

            void keys(const json::object& object, std::initializer_list<std::string_view> allowed)
            {
                for (const auto& member : object)
                {
                    if (std::ranges::find(allowed, view(member.key())) == allowed.end())
                    {
                        fail("unknown key '" + std::string{view(member.key())} + "' (expected " + listed(allowed) + ")");
                    }
                }
            }

            [[nodiscard]] const json::object* object(const json::value& value)
            {
                if (const auto* found = value.if_object())
                {
                    return found;
                }
                fail("expected an object");
                return nullptr;
            }

            [[nodiscard]] const json::array* array(const json::value& value)
            {
                if (const auto* found = value.if_array())
                {
                    return found;
                }
                fail("expected an array");
                return nullptr;
            }

            [[nodiscard]] std::string string(const json::value& value)
            {
                if (const auto* found = value.if_string())
                {
                    return std::string{found->data(), found->size()};
                }
                fail("expected a string");
                return {};
            }

            [[nodiscard]] static std::optional<Float> maybeNumber(const json::value& value)
            {
                if (const auto* real = value.if_double())
                {
                    return static_cast<Float>(*real);
                }
                if (const auto* integer = value.if_int64())
                {
                    return static_cast<Float>(*integer);
                }
                if (const auto* unsignedInteger = value.if_uint64())
                {
                    return static_cast<Float>(*unsignedInteger);
                }
                return std::nullopt;
            }

            [[nodiscard]] Float number(const json::value& value)
            {
                if (const auto found = maybeNumber(value))
                {
                    // (1e999 reads as infinity, as does what a Float doesn't hold)
                    if (std::isfinite(*found))
                    {
                        return *found;
                    }
                    fail("the number is too large");
                    return Zero<Float>();
                }
                fail("expected a number");
                return Zero<Float>();
            }

            [[nodiscard]] Float positive(const json::value& value)
            {
                const auto found = number(value);
                if (!(found > Zero<Float>()))
                {
                    fail("expected a number above 0");
                }
                return found;
            }

            [[nodiscard]] Float nonNegative(const json::value& value)
            {
                const auto found = number(value);
                if (!(found >= Zero<Float>()))
                {
                    fail("expected a number of at least 0");
                }
                return found;
            }

            [[nodiscard]] Float within(const json::value& value, const Float minimum, const Float maximum)
            {
                const auto found = number(value);
                if (!(found >= minimum && found <= maximum))
                {
                    fail(std::format("expected a number from {:g} to {:g}", minimum, maximum));
                }
                return found;
            }

            // Degrees Celsius
            [[nodiscard]] Float temperature(const json::value& value)
            {
                const auto found = number(value);
                if (!(found > AbsoluteZero))
                {
                    fail("expected a temperature above -273.15 degrees Celsius");
                }
                return found;
            }

            [[nodiscard]] Float positiveUpTo(const json::value& value, const Float maximum)
            {
                const auto found = number(value);
                if (!(found > Zero<Float>() && found <= maximum))
                {
                    fail(std::format("expected a number above 0 and at most {:g}", maximum));
                }
                return found;
            }

            [[nodiscard]] int integer(const json::value& value, const int minimum, const int maximum)
            {
                const auto* found = value.if_int64();
                if (!found || *found < minimum || *found > maximum)
                {
                    fail("expected a whole number from " + std::to_string(minimum) + " to " + std::to_string(maximum));
                    return minimum;
                }
                return static_cast<int>(*found);
            }

            [[nodiscard]] bool boolean(const json::value& value)
            {
                if (const auto* found = value.if_bool())
                {
                    return *found;
                }
                fail("expected true or false");
                return false;
            }

            template <ASizeT Count>
            [[nodiscard]] std::array<Float, Count> numbers(const json::value& value, const bool broadcast)
            {
                std::array<Float, Count> result{};
                if (const auto single = maybeNumber(value); single && broadcast)
                {
                    result.fill(*single);
                    return result;
                }
                const auto* found = value.if_array();
                if (!found || found->size() != Count)
                {
                    fail(
                        "expected an array of " + std::to_string(Count) + " numbers"
                        + (broadcast ? std::string{" or one number for all"} : std::string{})
                    );
                    return result;
                }
                for (auto index = Zero<ASizeT>(); index < Count; ++index)
                {
                    Scope scope{*this, "[" + std::to_string(index) + "]"};
                    result[index] = number((*found)[index]);
                }
                return result;
            }

            // Two numbers as the model's vector
            Float2 vector2(const json::value& value, const bool broadcast)
            {
                alignas(XMM_ALIGNMENT) const auto values = numbers<2>(value, broadcast);
                return Float2(values.data());
            }

            // Three numbers as the model's vector
            Float3 vector3(const json::value& value, const bool broadcast)
            {
                const auto values = numbers<3>(value, broadcast);
                return Float3(values.data());
            }

            template <typename Enum, ASizeT Count>
            [[nodiscard]] Enum enumeration(const json::value& value, const std::array<Named<Enum>, Count>& names)
            {
                const auto name = string(value);
                const auto found = std::ranges::find(names, std::string_view{name}, &Named<Enum>::name);
                if (found == names.end())
                {
                    if (ok())
                    {
                        fail("unknown value '" + name + "' (expected " + listed(names) + ")");
                    }
                    return names.front().value;
                }
                return found->value;
            }

            Float3 hex(const std::string& text)
            {
                const auto digits = text.starts_with('#') ? std::string_view{text}.substr(1) : std::string_view{text};
                unsigned value{};
                if (const auto [end, status] = std::from_chars(digits.data(), digits.data() + digits.size(), value, 16);
                    digits.size() != 6 || status != std::errc{} || end != digits.data() + digits.size())
                {
                    fail("expected a colour as #rrggbb");
                    return Zero<Float3>();
                }
                return Float3(
                    static_cast<Float>((value >> 16u) & 0xffu) / static_cast<Float>(255),
                    static_cast<Float>((value >> 8u) & 0xffu) / static_cast<Float>(255),
                    static_cast<Float>(value & 0xffu) / static_cast<Float>(255)
                );
            }

            // The spectrum and emission files read so far, by their names: the colours of one file share its table
            std::map<std::string, std::shared_ptr<const SpectrumTable>, std::less<>> spectrumFiles;
            std::map<std::string, std::shared_ptr<const SpectrumTable>, std::less<>> emissionFiles;

        public:
            std::string error;

            [[nodiscard]] bool ok() const noexcept
            {
                return error.empty();
            }

            void fail(const std::string& message)
            {
                if (ok())
                {
                    error = location() + message;
                }
            }

            // A Gaussian band: its peak and full width at half maximum in nm
            [[nodiscard]] Color band(const json::value& value)
            {
                const auto* found = object(value);
                if (!found)
                {
                    return {};
                }
                keys(*found, {"peak", "width"});
                if (!found->contains("peak"))
                {
                    fail("missing key 'peak'");
                }
                auto peak = Zero<Float>();
                auto width = Zero<Float>();
                field(*found, "peak", [&](const auto& v) { peak = positive(v); });
                field(*found, "width", [&](const auto& v) { width = nonNegative(v); });
                return Color::narrowBand(peak, width);
            }

            // A parametric spectrum: its Gaussian bands (a peak and a width in nm, a height) and its edges (a
            // wavelength and a width in nm, the values below and above); none of either, {}, is 1 everywhere
            [[nodiscard]] SpectrumShape shape(const json::object& found)
            {
                keys(found, {"bands", "edges"});
                SpectrumShape shape;
                const auto required = [this](const json::object& item, const std::initializer_list<const char*> names)
                {
                    for (const auto* name : names)
                    {
                        if (!item.contains(name))
                        {
                            fail("missing key '" + std::string{name} + "'");
                            return false;
                        }
                    }
                    return true;
                };
                field(found, "bands", [&](const auto& v)
                {
                    const auto* bands = array(v);
                    if (!bands)
                    {
                        return;
                    }
                    elements(*bands, [&](const auto& element)
                    {
                        const auto* item = object(element);
                        if (!item)
                        {
                            return;
                        }
                        keys(*item, {"peak", "width", "height"});
                        if (!required(*item, {"peak", "width"}))
                        {
                            return;
                        }
                        SpectralBand band;
                        field(*item, "peak", [&](const auto& n) { band.peak = positive(n); });
                        field(*item, "width", [&](const auto& n)
                        {
                            band.width = number(n);
                            if (!(band.width >= SpectralBand::MinWidth))
                            {
                                fail(std::format("expected a width of at least {:g} nm", SpectralBand::MinWidth));
                            }
                        });
                        field(*item, "height", [&](const auto& n) { band.height = nonNegative(n); });
                        shape.bands.push_back(band);
                    });
                });
                field(found, "edges", [&](const auto& v)
                {
                    const auto* edges = array(v);
                    if (!edges)
                    {
                        return;
                    }
                    elements(*edges, [&](const auto& element)
                    {
                        const auto* item = object(element);
                        if (!item)
                        {
                            return;
                        }
                        keys(*item, {"wavelength", "width", "below", "above"});
                        if (!required(*item, {"wavelength", "width"}))
                        {
                            return;
                        }
                        SpectralEdge edge;
                        field(*item, "wavelength", [&](const auto& n) { edge.wavelength = positive(n); });
                        field(*item, "width", [&](const auto& n) { edge.width = nonNegative(n); });
                        field(*item, "below", [&](const auto& n) { edge.below = nonNegative(n); });
                        field(*item, "above", [&](const auto& n) { edge.above = nonNegative(n); });
                        shape.edges.push_back(edge);
                    });
                });
                return shape;
            }

            // A measured spectrum (or emission: data/emissions): a file of data/spectra by its name, a table of values
            // every step nm from start on, or a parametric spectrum
            [[nodiscard]] Color spectrum(const json::value& value, const ColorSpace space = ColorSpace::Spectrum)
            {
                const auto emission = space == ColorSpace::Emission;
                const auto colorOf = [emission](std::shared_ptr<const SpectrumTable> table)
                {
                    return emission ? Color::ofEmission(std::move(table)) : Color::ofSpectrum(std::move(table));
                };
                if (value.is_string())
                {
                    const auto name = string(value);
                    auto& files = emission ? emissionFiles : spectrumFiles;
                    if (const auto known = files.find(name); known != files.end())
                    {
                        return colorOf(known->second);
                    }
                    auto loaded = loadSpectrumFile(name, emission ? EmissionsDirectory : SpectraDirectory);
                    if (!loaded)
                    {
                        fail(loaded.error());
                        return {};
                    }
                    files.emplace(name, *loaded);
                    return colorOf(std::move(*loaded));
                }
                const auto* found = object(value);
                if (!found)
                {
                    return {};
                }
                if (found->empty() || found->contains("bands") || found->contains("edges"))
                {
                    return colorOf(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(shape(*found))));
                }
                keys(*found, {"start", "step", "values"});
                for (const auto key : {"start", "values"})
                {
                    if (!found->contains(key))
                    {
                        fail("missing key '" + std::string{key} + "'");
                        return {};
                    }
                }
                SpectrumTable table;
                field(*found, "start", [&](const auto& v) { table.first = positive(v); });
                field(*found, "step", [&](const auto& v) { table.step = positive(v); });
                field(*found, "values", [&](const auto& v)
                {
                    const auto* values = array(v);
                    if (!values)
                    {
                        return;
                    }
                    if (values->empty())
                    {
                        fail("expected a value at least");
                        return;
                    }
                    elements(*values, [&](const auto& element) { table.values.push_back(nonNegative(element)); });
                });
                if (table.values.size() > 1 && !found->contains("step"))
                {
                    fail("missing key 'step' (between the values)");
                }
                return colorOf(std::make_shared<const SpectrumTable>(std::move(table)));
            }

            [[nodiscard]] Color color(const json::value& value)
            {
                const auto* found = object(value);
                const std::initializer_list<std::string_view> spaces{
                    "srgb", "linear-srgb", "xyz", "xyY", "hsv", "blackbody", "illuminant", "lamp", "band", "spectrum",
                    "emission"
                };
                if (!found || found->size() != 1)
                {
                    if (found)
                    {
                        fail("expected a colour: an object of one of " + listed(spaces));
                    }
                    return {};
                }
                const auto& member = *found->begin();
                const auto key = view(member.key());
                Scope scope{*this, std::string{key}};
                const auto& values = member.value();
                if (key == "srgb")
                {
                    if (values.is_string())
                    {
                        return {ColorSpace::SRGB, hex(string(values))};
                    }
                    return {ColorSpace::SRGB, vector3(values, false)};
                }
                if (key == "linear-srgb")
                {
                    return {ColorSpace::LinearSRGB, vector3(values, false)};
                }
                if (key == "xyz")
                {
                    return {ColorSpace::XYZ, vector3(values, false)};
                }
                if (key == "xyY")
                {
                    return {ColorSpace::XyY, vector3(values, false)};
                }
                if (key == "hsv")
                {
                    return {ColorSpace::HSV, vector3(values, false)};
                }
                if (key == "blackbody")
                {
                    return Color::blackbody(positive(values));
                }
                if (key == "illuminant")
                {
                    return Color::illuminant(enumeration(values, Illuminants));
                }
                if (key == "lamp")
                {
                    return Color::ofLamp(enumeration(values, Lamps));
                }
                if (key == "band")
                {
                    return band(values);
                }
                if (key == "spectrum")
                {
                    return spectrum(values);
                }
                if (key == "emission")
                {
                    return spectrum(values, ColorSpace::Emission);
                }
                fail("unknown colour space (expected " + listed(spaces) + ")");
                return {};
            }

            [[nodiscard]] ChannelModel channel(const json::value& value)
            {
                if (const auto single = maybeNumber(value))
                {
                    return ChannelModel::constant(Color::grey(*single));
                }
                if (value.is_string())
                {
                    if (string(value) != "normals")
                    {
                        fail(
                            "expected 'normals', a number, a colour or an object of 'texture', 'noise', 'solidNoise', "
                            "'waves', 'product' or 'layers'"
                        );
                    }
                    return ChannelModel::normals();
                }
                const auto* found = object(value);
                if (!found)
                {
                    return {};
                }
                if (found->contains("texture"))
                {
                    keys(*found, {"texture", "linear", "wrap", "channel"});
                    ChannelModel channel;
                    channel.kind = ChannelKind::Texture;
                    field(*found, "texture", [&](const auto& v) { channel.texture = string(v); });
                    field(*found, "linear", [&](const auto& v) { channel.linear = boolean(v); });
                    field(*found, "wrap", [&](const auto& v) { channel.wrap = enumeration(v, TextureWraps); });
                    field(*found, "channel", [&](const auto& v)
                    {
                        channel.imageChannel = enumeration(v, ImageChannels);
                    });
                    return channel;
                }
                if (found->contains("noise"))
                {
                    keys(*found, {"noise", "octaves", "seed"});
                    ChannelModel channel;
                    channel.kind = ChannelKind::Noise;
                    field(*found, "noise", [&](const auto& v) { channel.noise = enumeration(v, NoiseKinds); });
                    field(*found, "octaves", [&](const auto& v) { channel.octaves = integer(v, 1, 8); });
                    field(*found, "seed", [&](const auto& v) { channel.seed = integer(v, 0, 1 << 30); });
                    return channel;
                }
                if (found->contains("solidNoise"))
                {
                    keys(*found, {"solidNoise"});
                    ChannelModel channel;
                    channel.kind = ChannelKind::SolidNoise;
                    field(*found, "solidNoise", [&](const auto& v) { channel.solidNoise = solidNoise(v); });
                    return channel;
                }
                if (found->contains("waves"))
                {
                    keys(*found, {"waves"});
                    return ChannelModel::wavesOf(waves(*found->if_contains("waves")));
                }
                if (found->contains("product"))
                {
                    keys(*found, {"product"});
                    ChannelModel channel;
                    channel.kind = ChannelKind::Product;
                    field(*found, "product", [&](const auto& v)
                    {
                        if (const auto* factors = array(v))
                        {
                            elements(*factors, [&](const auto& factor) { channel.factors.push_back(this->channel(factor)); });
                        }
                    });
                    return channel;
                }
                if (found->contains("layers"))
                {
                    keys(*found, {"layers"});
                    ChannelModel channel;
                    channel.kind = ChannelKind::Layers;
                    field(*found, "layers", [&](const auto& v)
                    {
                        const auto* layers = array(v);
                        if (layers && layers->empty())
                        {
                            fail("expected a layer at least");
                            return;
                        }
                        if (layers)
                        {
                            elements(*layers, [&](const auto& each)
                            {
                                channel.layers.push_back(this->layer(each, channel.layers.empty()));
                            });
                        }
                    });
                    return channel;
                }
                return ChannelModel::constant(color(value));
            }

            // The lowest and the highest height of [lowest, highest], none for null
            void heightLimits(const json::value& value, std::optional<Float>& lowestOut,
                              std::optional<Float>& highestOut)
            {
                const auto* limits = array(value);
                if (!limits || limits->size() != 2)
                {
                    fail("expected the lowest and the highest height, null for no limit");
                    return;
                }
                const auto limit = [&](const json::value& each)
                {
                    return each.is_null() ? std::nullopt : std::optional{number(each)};
                };
                lowestOut = limit((*limits)[0]);
                highestOut = limit((*limits)[1]);
            }

            // A layer of a channel, with its place; the lowest one lies everywhere
            [[nodiscard]] ChannelModel layer(const json::value& value, const bool lowest)
            {
                const auto* found = object(value);
                if (!found)
                {
                    return {};
                }
                if (lowest)
                {
                    keys(*found, {"channel"});
                }
                else
                {
                    keys(*found, {"channel", "height", "heightBlend", "slope", "slopeBlend", "cover", "patchSize",
                                  "patchSoftness", "seed"});
                }
                ChannelModel layer;
                if (!found->contains("channel"))
                {
                    fail("expected the layer's 'channel'");
                    return layer;
                }
                field(*found, "channel", [&](const auto& v) { layer = channel(v); });
                auto& place = layer.place;
                field(*found, "height", [&](const auto& v) { heightLimits(v, place.lowest, place.highest); });
                field(*found, "heightBlend", [&](const auto& v) { place.heightBlend = nonNegative(v); });
                field(*found, "slope", [&](const auto& v)
                {
                    const auto limits = vector2(v, false);
                    if (anyTrue(limits < Zero<Float2>()) || anyTrue(limits > Float2(LargestSlope)))
                    {
                        fail("expected the flattest and the steepest slope in degrees, from 0 to 180");
                    }
                    place.flattest = x(limits);
                    place.steepest = y(limits);
                });
                field(*found, "slopeBlend", [&](const auto& v)
                {
                    place.slopeBlend = within(v, Zero<Float>(), LargestSlope);
                });
                field(*found, "cover", [&](const auto& v) { place.cover = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "patchSize", [&](const auto& v) { place.patchSize = nonNegative(v); });
                field(*found, "patchSoftness", [&](const auto& v)
                {
                    place.patchSoftness = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "seed", [&](const auto& v) { place.seed = integer(v, 0, LayerPlaceModel::MaxSeed); });
                return layer;
            }

            // A noise that fills the object's space
            [[nodiscard]] SolidNoiseModel solidNoise(const json::value& value)
            {
                SolidNoiseModel noise;
                const auto* found = object(value);
                if (!found)
                {
                    return noise;
                }
                keys(*found, {"size", "shape", "octaves", "detail", "seed", "tubeRadius"});
                field(*found, "size", [&](const auto& v)
                {
                    noise.size = vector3(v, true);
                    if (!allTrue(noise.size > Zero<Float3>()))
                    {
                        fail("expected sizes above 0");
                    }
                });
                field(*found, "shape", [&](const auto& v) { noise.shape = enumeration(v, NoiseShapes); });
                field(*found, "octaves", [&](const auto& v)
                {
                    noise.octaves = integer(v, 1, SolidNoiseModel::MaxOctaves);
                });
                field(*found, "detail", [&](const auto& v) { noise.detail = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "seed", [&](const auto& v) { noise.seed = integer(v, 0, SolidNoiseModel::MaxSeed); });
                field(*found, "tubeRadius", [&](const auto& v) { noise.tubeRadius = positive(v); });
                return noise;
            }

            // A wind's waves on water
            [[nodiscard]] WavesModel waves(const json::value& value)
            {
                WavesModel waves;
                if (const auto* found = object(value))
                {
                    keys(*found, {"wind", "direction", "fetch", "time", "seed"});
                    field(*found, "wind", [&](const auto& v) { waves.wind = nonNegative(v); });
                    field(*found, "direction", [&](const auto& v) { waves.direction = number(v); });
                    field(*found, "fetch", [&](const auto& v) { waves.fetch = positive(v); });
                    field(*found, "time", [&](const auto& v) { waves.time = number(v); });
                    field(*found, "seed", [&](const auto& v) { waves.seed = integer(v, 0, WavesModel::MaxSeed); });
                }
                return waves;
            }

            // The deprecated form of a material's absorption, lengths per linear sRGB channel: the largest one is the
            // distance, after which white light has the colour exp(-distance / length) (black where a length is 0);
            // without a length above 0 it is black after the distance 1
            static void absorptionOfLengths(MaterialModel& material, const Float3& given) noexcept
            {
                const auto lengths = max(given, Zero<Float3>());
                const auto longest = max(lengths);
                if (!(longest > Zero<Float>()) || !std::isfinite(longest))
                {
                    material.absorptionDistance = One<Float>();
                    material.absorptionColor = Color{ColorSpace::LinearSRGB, Zero<Float3>()};
                    return;
                }
                material.absorptionDistance = longest;
                material.absorptionColor = Color{
                    ColorSpace::LinearSRGB,
                    select(lengths > Zero<Float3>(), exp(-Float3(longest) / lengths), Zero<Float3>())
                };
            }

            // The deprecated form of a material's scattering, mean free paths per linear sRGB channel: the largest one
            // is the distance, their shares of it the tint (white without a path above 0)
            static void scatteringOfLengths(MaterialModel& material, const Float3& given) noexcept
            {
                const auto lengths = max(given, Zero<Float3>());
                const auto longest = max(lengths);
                if (!(longest > Zero<Float>()) || !std::isfinite(longest))
                {
                    material.scatteringDistance = Zero<Float>();
                    material.scatteringTint = Color{};
                    return;
                }
                material.scatteringDistance = longest;
                material.scatteringTint = Color{ColorSpace::LinearSRGB, lengths / Float3(longest)};
            }

            // A material's colour beyond the visible: a level per side, or a measured spectrum
            [[nodiscard]] BeyondVisibleModel beyondVisible(const json::value& value)
            {
                BeyondVisibleModel beyond;
                const auto* found = object(value);
                if (!found)
                {
                    return beyond;
                }
                keys(*found, {"nearInfrared", "ultraviolet", "spectrum"});
                if (found->contains("spectrum") && found->size() > 1)
                {
                    fail("a spectrum takes the place of the levels: either of them");
                    return beyond;
                }
                field(*found, "nearInfrared", [&](const auto& v)
                {
                    beyond.nearInfrared = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "ultraviolet", [&](const auto& v)
                {
                    beyond.ultraviolet = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "spectrum", [&](const auto& v) { beyond.spectrum = spectrum(v).spectrum; });
                return beyond;
            }

            // How a thermal camera sees a material
            [[nodiscard]] MaterialHeatModel materialHeat(const json::value& value)
            {
                MaterialHeatModel heat;
                if (const auto* found = object(value))
                {
                    keys(*found, {"substance", "thickness", "emissivity", "refractionIndex", "efficacy",
                                  "temperature"});
                    field(*found, "substance", [&](const auto& v) { heat.substance = enumeration(v, Substances); });
                    field(*found, "thickness", [&](const auto& v) { heat.thickness = nonNegative(v); });
                    field(*found, "efficacy", [&](const auto& v) { heat.efficacy = positive(v); });
                    field(*found, "temperature", [&](const auto& v) { heat.temperature = objectTemperature(v); });
                    field(*found, "emissivity", [&](const auto& v)
                    {
                        heat.emissivity = within(v, Zero<Float>(), One<Float>());
                    });
                    field(*found, "refractionIndex", [&](const auto& v) { heat.refractionIndex = positive(v); });
                }
                return heat;
            }

            // An object's temperature: a number, or with a pattern an object
            [[nodiscard]] TemperatureModel objectTemperature(const json::value& value)
            {
                TemperatureModel model;
                if (!value.is_object())
                {
                    model.celsius = temperature(value);
                    return model;
                }
                const auto& found = value.get_object();
                keys(found, {"value", "conductance", "pattern", "span"});
                if (found.contains("span") && !found.contains("pattern"))
                {
                    fail("a 'span' needs a 'pattern'");
                }
                if (found.contains("conductance") && !found.contains("value"))
                {
                    fail("a 'conductance' needs a 'value'");
                }
                field(found, "value", [&](const auto& v) { model.celsius = temperature(v); });
                field(found, "conductance", [&](const auto& v) { model.conductance = nonNegative(v); });
                field(found, "pattern", [&](const auto& v) { model.pattern = channel(v); });
                field(found, "span", [&](const auto& v) { model.span = number(v); });
                return model;
            }

            [[nodiscard]] HeatModel sceneHeat(const json::value& value)
            {
                HeatModel heat;
                if (const auto* found = object(value))
                {
                    keys(*found, {"air", "sky", "wind", "whiteIlluminance", "unitsPerMeter", "dailyRange",
                                  "humidity", "pressure"});
                    field(*found, "pressure", [&](const auto& v) { heat.pressure = nonNegative(v); });
                    field(*found, "unitsPerMeter", [&](const auto& v) { heat.unitsPerMeter = positive(v); });
                    field(*found, "dailyRange", [&](const auto& v) { heat.dailyRange = nonNegative(v); });
                    field(*found, "humidity", [&](const auto& v)
                    {
                        heat.humidity = within(v, Zero<Float>(), static_cast<Float>(100));
                    });
                    field(*found, "wind", [&](const auto& v) { heat.wind = nonNegative(v); });
                    field(*found, "whiteIlluminance", [&](const auto& v) { heat.whiteIlluminance = nonNegative(v); });
                    field(*found, "air", [&](const auto& v) { heat.air = temperature(v); });
                    field(*found, "sky", [&](const auto& v) { heat.sky = temperature(v); });
                }
                return heat;
            }

            [[nodiscard]] MaterialModel material(const json::value& value)
            {
                MaterialModel material;
                const auto* found = object(value);
                if (!found)
                {
                    return material;
                }
                keys(
                    *found, {"type", "color", "metal", "specular", "roughness", "metalness", "ior", "glass",
                             "abbeNumber", "film", "absorption", "scattering", "translucency", "transmitted", "sheen",
                             "method", "anisotropy", "cloudiness", "brightness", "beyondVisible", "heat",
                             "bumpHeight", "channels"}
                );
                field(*found, "type", [&](const auto& v) { material.type = enumeration(v, MaterialTypes); });
                if (material.type == MaterialType::Dielectric)
                {
                    material.ior = OneHalf<Float>();
                }
                field(*found, "color", [&](const auto& v) { material.color = color(v); });
                field(*found, "metal", [&](const auto& v) { material.metal = enumeration(v, Metals); });
                field(*found, "specular", [&](const auto& v) { material.specular = nonNegative(v); });
                field(*found, "roughness", [&](const auto& v) { material.roughness = nonNegative(v); });
                field(*found, "metalness", [&](const auto& v)
                {
                    material.metalness = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "ior", [&](const auto& v) { material.ior = positive(v); });
                field(*found, "glass", [&](const auto& v) { material.glass = enumeration(v, Glasses); });
                // a glass without an ior keeps its own index there
                if (material.glass && !found->contains("ior"))
                {
                    material.ior = raytracer::spectral::Dispersion::indexOf(*material.glass);
                }
                if (material.type != MaterialType::Dielectric)
                {
                    // a glass is a dielectric's: the others have its index alone
                    material.glass.reset();
                }
                field(*found, "abbeNumber", [&](const auto& v)
                {
                    material.abbeNumber = positive(v);
                    // Cauchy's law around the ior stays above an index of 0 from 380 to 780 nm
                    const auto least = raytracer::spectral::Dispersion::leastAbbeNumber(material.ior);
                    if (ok() && material.type == MaterialType::Dielectric && !material.glass
                        && !(material.abbeNumber > least))
                    {
                        fail(std::format("expected a number above {:g} for the ior {:g}", least, material.ior));
                    }
                });
                field(*found, "film", [&](const auto& v)
                {
                    const auto* film = object(v);
                    if (!film)
                    {
                        return;
                    }
                    keys(*film, {"ior", "thickness"});
                    field(*film, "ior", [&](const auto& n) { material.filmIor = positive(n); });
                    field(*film, "thickness", [&](const auto& t) { material.filmThickness = nonNegative(t); });
                });
                field(*found, "absorption", [&](const auto& v)
                {
                    if (!v.is_object())
                    {
                        absorptionOfLengths(material, vector3(v, true));
                        return;
                    }
                    const auto& absorption = v.get_object();
                    keys(absorption, {"color", "distance"});
                    field(absorption, "color", [&](const auto& c) { material.absorptionColor = color(c); });
                    field(absorption, "distance", [&](const auto& d) { material.absorptionDistance = positive(d); });
                });
                field(*found, "scattering", [&](const auto& v)
                {
                    if (!v.is_object())
                    {
                        scatteringOfLengths(material, vector3(v, true));
                        return;
                    }
                    const auto& scattering = v.get_object();
                    keys(scattering, {"color", "distance"});
                    field(scattering, "color", [&](const auto& c) { material.scatteringTint = color(c); });
                    field(scattering, "distance", [&](const auto& d)
                    {
                        material.scatteringDistance = nonNegative(d);
                    });
                });
                field(*found, "translucency", [&](const auto& v)
                {
                    material.translucency = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "transmitted", [&](const auto& v) { material.transmitted = color(v); });
                field(*found, "sheen", [&](const auto& v) { material.sheen = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "method", [&](const auto& v)
                {
                    material.subsurfaceMethod = enumeration(v, ScatteringMethods);
                });
                field(*found, "anisotropy", [&](const auto& v)
                {
                    material.anisotropy = within(v, -MaterialModel::MaxAnisotropy, MaterialModel::MaxAnisotropy);
                });
                field(*found, "cloudiness", [&](const auto& v)
                {
                    material.cloudiness = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "brightness", [&](const auto& v) { material.brightness = nonNegative(v); });
                field(*found, "beyondVisible", [&](const auto& v) { material.beyondVisible = beyondVisible(v); });
                field(*found, "heat", [&](const auto& v) { material.heat = materialHeat(v); });
                field(*found, "bumpHeight", [&](const auto& v) { material.bumpHeight = number(v); });
                field(*found, "channels", [&](const auto& v)
                {
                    const auto* channels = object(v);
                    if (!channels)
                    {
                        return;
                    }
                    keys(
                        *channels,
                        {"diffusion", "reflectance", "specular", "roughness", "transmittance", "emittance", "subsurface",
                         "translucency", "film", "metalness", "bump"}
                    );
                    for (const auto& [channel, name] : MaterialChannels)
                    {
                        field(*channels, name, [&](const auto& c) { material.channelOverride(channel) = this->channel(c); });
                    }
                });
                return material;
            }

            // The sides of a pyramid's end
            Float2 sides(const json::value& value)
            {
                const auto found = vector2(value, true);
                if (anyTrue(found < Zero<Float2>()))
                {
                    fail("expected sides of at least 0");
                }
                return found;
            }

            // A lathe's profile: from 2 to raytracer::Lathe::MaxPoints points (radius, height), the radii at least 0
            std::vector<Float2> profile(const json::value& value)
            {
                std::vector<Float2> points;
                const auto* found = array(value);
                if (!found)
                {
                    return points;
                }
                if (found->size() < Two<ASizeT>() || found->size() > raytracer::Lathe::MaxPoints)
                {
                    fail(std::format("expected from 2 to {} points (radius, height)", raytracer::Lathe::MaxPoints));
                    return points;
                }
                elements(*found, [&](const auto& element)
                {
                    const auto point = vector2(element, false);
                    if (x(point) < Zero<Float>())
                    {
                        fail("expected a radius of at least 0");
                    }
                    points.push_back(point);
                });
                return points;
            }

            // A tube path's points: from 2 to FormModel::MaxPathPoints
            std::vector<Float3> pathPoints(const json::value& value)
            {
                std::vector<Float3> points;
                const auto* found = array(value);
                if (!found)
                {
                    return points;
                }
                if (found->size() < Two<ASizeT>() || found->size() > FormModel::MaxPathPoints)
                {
                    fail(std::format("expected from 2 to {} points (x, y, z)", FormModel::MaxPathPoints));
                    return points;
                }
                elements(*found, [&](const auto& element) { points.push_back(vector3(element, false)); });
                return points;
            }

            // The sides of a rectangle above 0, or one number for both
            Float2 positiveSides(const json::value& value)
            {
                const auto found = vector2(value, true);
                if (!allTrue(found > Zero<Float2>()))
                {
                    fail("expected sides above 0");
                }
                return found;
            }

            // A landscape's clearing: the keys of its shape alone
            [[nodiscard]] ClearingModel clearing(const json::value& value)
            {
                ClearingModel clearing;
                const auto* found = object(value);
                if (!found)
                {
                    return clearing;
                }
                if (!found->contains("shape"))
                {
                    fail("missing key 'shape'");
                    return clearing;
                }
                field(*found, "shape", [&](const auto& v) { clearing.shape = enumeration(v, ClearingShapes); });
                const auto required = [&](const std::string_view key)
                {
                    if (!found->contains(key))
                    {
                        fail("missing key '" + std::string{key} + "'");
                    }
                };
                switch (clearing.shape)
                {
                case ClearingShape::Rectangle:
                    keys(*found, {"shape", "position", "size", "rotation", "margin", "blend", "height"});
                    break;
                case ClearingShape::Disc:
                    keys(*found, {"shape", "position", "radius", "margin", "blend", "height"});
                    break;
                case ClearingShape::Outline:
                    keys(*found, {"shape", "points", "margin", "blend", "height"});
                    required("points");
                    break;
                case ClearingShape::Objects:
                    keys(*found, {"shape", "objects", "margin", "blend", "height"});
                    required("objects");
                    break;
                }
                field(*found, "position", [&](const auto& v) { clearing.position = vector2(v, false); });
                field(*found, "size", [&](const auto& v) { clearing.size = positiveSides(v); });
                field(*found, "rotation", [&](const auto& v) { clearing.rotation = number(v); });
                field(*found, "radius", [&](const auto& v) { clearing.radius = positive(v); });
                field(*found, "points", [&](const auto& v)
                {
                    const auto* points = array(v);
                    if (points && points->size() < static_cast<ASizeT>(3))
                    {
                        fail("expected 3 points (x, z) at least");
                    }
                    else if (points)
                    {
                        elements(*points, [&](const auto& point) { clearing.points.push_back(vector2(point, false)); });
                    }
                });
                field(*found, "objects", [&](const auto& v) { clearing.objects = objectNames(v); });
                field(*found, "margin", [&](const auto& v) { clearing.margin = nonNegative(v); });
                field(*found, "blend", [&](const auto& v) { clearing.blend = nonNegative(v); });
                field(*found, "height", [&](const auto& v) { clearing.height = number(v); });
                return clearing;
            }

            // The names of objects of the scene
            [[nodiscard]] std::vector<std::string> objectNames(const json::value& value)
            {
                std::vector<std::string> found;
                if (const auto* names = array(value))
                {
                    elements(*names, [&](const auto& name) { found.push_back(string(name)); });
                }
                return found;
            }

            // What is cut out of a landscape: a solid as a CSG layer's operand, or the box around objects
            [[nodiscard]] LandscapeCutModel landscapeCut(const json::value& value)
            {
                LandscapeCutModel cut;
                const auto* found = object(value);
                if (!found)
                {
                    return cut;
                }
                if (!found->contains("objects"))
                {
                    cut.solid = layerOperand(*found);
                    return cut;
                }
                cut.shape = CutShape::Objects;
                keys(*found, {"objects", "margin", "material"});
                field(*found, "objects", [&](const auto& v) { cut.objects = objectNames(v); });
                field(*found, "margin", [&](const auto& v) { cut.margin = nonNegative(v); });
                field(*found, "material", [&](const auto& v) { cut.solid.material = material(v); });
                return cut;
            }

            [[nodiscard]] LandscapeModel landscape(const json::object& found)
            {
                LandscapeModel landscape;
                keys(
                    found, {"type", "seed", "size", "height", "featureSize", "roughness", "ridges", "warp", "edge",
                            "erosion", "steepest", "depth", "resolution", "clearings", "cuts"}
                );
                field(found, "seed", [&](const auto& v) { landscape.seed = integer(v, 0, LandscapeModel::MaxSeed); });
                field(found, "size", [&](const auto& v) { landscape.size = positiveSides(v); });
                field(found, "height", [&](const auto& v) { landscape.height = nonNegative(v); });
                field(found, "featureSize", [&](const auto& v) { landscape.featureSize = positive(v); });
                field(found, "roughness", [&](const auto& v)
                {
                    landscape.roughness = within(v, Zero<Float>(), One<Float>());
                });
                field(found, "ridges",
                      [&](const auto& v) { landscape.ridges = within(v, Zero<Float>(), One<Float>()); });
                field(found, "warp", [&](const auto& v) { landscape.warp = nonNegative(v); });
                field(found, "edge", [&](const auto& v) { landscape.edge = nonNegative(v); });
                field(found, "erosion", [&](const auto& v) { landscape.erosion = nonNegative(v); });
                field(found, "steepest", [&](const auto& v)
                {
                    landscape.steepest = within(v, Zero<Float>(), static_cast<Float>(90));
                });
                field(found, "depth", [&](const auto& v) { landscape.depth = nonNegative(v); });
                field(found, "resolution", [&](const auto& v)
                {
                    landscape.resolution = integer(v, 1, LandscapeModel::MaxResolution);
                });
                field(found, "clearings", [&](const auto& v)
                {
                    if (const auto* clearings = array(v))
                    {
                        elements(*clearings, [&](const auto& each) { landscape.clearings.push_back(clearing(each)); });
                    }
                });
                field(found, "cuts", [&](const auto& v)
                {
                    if (const auto* cuts = array(v))
                    {
                        elements(*cuts, [&](const auto& each) { landscape.cuts.push_back(landscapeCut(each)); });
                    }
                });
                return landscape;
            }

            // A level of a tree's branches
            [[nodiscard]] TreeBranchesModel treeBranches(const json::value& value)
            {
                TreeBranchesModel branches;
                const auto* found = object(value);
                if (!found)
                {
                    return branches;
                }
                keys(*found,
                     {"count", "perWhorl", "arrangement", "bare", "length", "lengthVariation", "angle", "tipAngle",
                              "angleVariation", "turn", "bend", "wobble"});
                const auto numberField = [&](const std::string_view key, Float& member)
                {
                    field(*found, key, [&](const auto& v) { member = number(v); });
                };
                const auto shareField = [&](const std::string_view key, Float& member)
                {
                    field(*found, key, [&](const auto& v) { member = within(v, Zero<Float>(), One<Float>()); });
                };
                field(*found, "count", [&](const auto& v) { branches.count = integer(v, 0, TreeModel::MaxCount); });
                field(*found, "perWhorl",
                      [&](const auto& v) { branches.perWhorl = integer(v, 1, TreeModel::MaxCount); });
                field(*found, "arrangement", [&](const auto& v)
                {
                    branches.arrangement = enumeration(v, BranchArrangements);
                });
                shareField("bare", branches.bare);
                field(*found, "length", [&](const auto& v) { branches.length = nonNegative(v); });
                shareField("lengthVariation", branches.lengthVariation);
                numberField("angle", branches.angle);
                numberField("tipAngle", branches.tipAngle);
                numberField("angleVariation", branches.angleVariation);
                numberField("turn", branches.turn);
                field(*found, "bend", [&](const auto& v)
                {
                    branches.bend = within(v, NegativeOne<Float>(), One<Float>());
                });
                numberField("wobble", branches.wobble);
                return branches;
            }

            [[nodiscard]] TreeLeavesModel treeLeaves(const json::value& value)
            {
                TreeLeavesModel leaves;
                const auto* found = object(value);
                if (!found)
                {
                    return leaves;
                }
                keys(*found,
                     {"shape", "count", "share", "arrangement", "bare", "size", "sizeVariation", "width", "angle",
                              "angleVariation", "bend", "facing"});
                const auto numberField = [&](const std::string_view key, Float& member)
                {
                    field(*found, key, [&](const auto& v) { member = number(v); });
                };
                const auto shareField = [&](const std::string_view key, Float& member)
                {
                    field(*found, key, [&](const auto& v) { member = within(v, Zero<Float>(), One<Float>()); });
                };
                field(*found, "shape", [&](const auto& v) { leaves.shape = enumeration(v, LeafShapes); });
                field(*found, "count", [&](const auto& v) { leaves.count = integer(v, 0, TreeModel::MaxCount); });
                shareField("share", leaves.share);
                field(*found, "arrangement",
                      [&](const auto& v) { leaves.arrangement = enumeration(v, BranchArrangements); });
                shareField("bare", leaves.bare);
                field(*found, "size", [&](const auto& v) { leaves.size = positive(v); });
                shareField("sizeVariation", leaves.sizeVariation);
                field(*found, "width", [&](const auto& v) { leaves.width = positive(v); });
                numberField("angle", leaves.angle);
                numberField("angleVariation", leaves.angleVariation);
                field(*found, "bend",
                      [&](const auto& v) { leaves.bend = within(v, NegativeOne<Float>(), One<Float>()); });
                shareField("facing", leaves.facing);
                return leaves;
            }

            [[nodiscard]] StormModel storm(const json::value& value)
            {
                StormModel storm;
                if (const auto* found = object(value))
                {
                    keys(*found, {"speed", "direction", "yearsAgo"});
                    field(*found, "speed", [&](const auto& v) { storm.speed = nonNegative(v); });
                    field(*found, "direction", [&](const auto& v) { storm.direction = number(v); });
                    field(*found, "yearsAgo", [&](const auto& v) { storm.yearsAgo = nonNegative(v); });
                }
                return storm;
            }

            // What a tree went through
            [[nodiscard]] TreeConditionModel treeCondition(const json::value& value)
            {
                TreeConditionModel condition;
                if (const auto* found = object(value))
                {
                    keys(*found, {"shade", "drought", "yearsDead", "yearsToRot", "mossYears", "fungi", "storm",
                                  "anchorage", "strength"});
                    field(*found, "shade",
                          [&](const auto& v) { condition.shade = within(v, Zero<Float>(), One<Float>()); });
                    field(*found, "drought",
                          [&](const auto& v) { condition.drought = within(v, Zero<Float>(), One<Float>()); });
                    field(*found, "yearsDead", [&](const auto& v) { condition.yearsDead = nonNegative(v); });
                    field(*found, "yearsToRot", [&](const auto& v) { condition.yearsToRot = positive(v); });
                    field(*found, "mossYears", [&](const auto& v) { condition.mossYears = nonNegative(v); });
                    field(*found, "fungi", [&](const auto& v) { condition.fungi = nonNegative(v); });
                    field(*found, "storm", [&](const auto& v) { condition.storm = storm(v); });
                    field(*found, "anchorage", [&](const auto& v) { condition.anchorage = nonNegative(v); });
                    field(*found, "strength", [&](const auto& v) { condition.strength = nonNegative(v); });
                }
                return condition;
            }

            [[nodiscard]] TreeModel tree(const json::object& found)
            {
                TreeModel tree;
                keys(found, {"type", "seed", "height", "trunkRadius", "flare", "stems", "stemVariation", "lean",
                             "leanVariation", "forks", "forkAngle", "bend", "wobble", "crown", "thinning", "branches",
                             "leaves", "detail", "condition"});
                const auto numberField = [&](const std::string_view key, Float& member)
                {
                    field(found, key, [&](const auto& v) { member = number(v); });
                };
                field(found, "seed", [&](const auto& v) { tree.seed = integer(v, 0, TreeModel::MaxSeed); });
                field(found, "height", [&](const auto& v) { tree.height = positive(v); });
                field(found, "trunkRadius", [&](const auto& v) { tree.trunkRadius = positive(v); });
                field(found, "flare", [&](const auto& v) { tree.flare = nonNegative(v); });
                field(found, "stems", [&](const auto& v) { tree.stems = integer(v, 1, TreeModel::MaxCount); });
                field(found, "stemVariation", [&](const auto& v)
                {
                    tree.stemVariation = within(v, Zero<Float>(), One<Float>());
                });
                numberField("lean", tree.lean);
                numberField("leanVariation", tree.leanVariation);
                field(found, "forks", [&](const auto& v) { tree.forks = integer(v, 0, TreeModel::MaxForks); });
                numberField("forkAngle", tree.forkAngle);
                field(found, "bend", [&](const auto& v) { tree.bend = within(v, NegativeOne<Float>(), One<Float>()); });
                numberField("wobble", tree.wobble);
                field(found, "crown", [&](const auto& v) { tree.crown = enumeration(v, CrownShapes); });
                field(found, "thinning", [&](const auto& v) { tree.thinning = nonNegative(v); });
                field(found, "branches", [&](const auto& v)
                {
                    tree.branches.clear();
                    if (const auto* levels = array(v))
                    {
                        elements(*levels, [&](const auto& each) { tree.branches.push_back(treeBranches(each)); });
                    }
                });
                field(found, "leaves", [&](const auto& v) { tree.leaves = treeLeaves(v); });
                field(found, "detail", [&](const auto& v) { tree.detail = integer(v, 1, TreeModel::MaxDetail); });
                field(found, "condition", [&](const auto& v) { tree.condition = treeCondition(v); });
                return tree;
            }

            // The parameters of an analytic form, each left out at its kind's default
            void formParameters(const json::object& found, FormModel& form)
            {
                const auto nonNegativeField = [&](const std::string_view key, Float& member)
                {
                    field(found, key, [&](const auto& v) { member = nonNegative(v); });
                };
                const auto positiveField = [&](const std::string_view key, Float& member, const Float maximum)
                {
                    field(found, key, [&](const auto& v) { member = positiveUpTo(v, maximum); });
                };
                switch (form.kind)
                {
                case FormKind::Cone:
                    keys(found, {"type", "bottomRadius", "topRadius"});
                    nonNegativeField("bottomRadius", form.bottomRadius);
                    nonNegativeField("topRadius", form.topRadius);
                    break;
                case FormKind::RoundCone:
                    keys(found, {"type", "bottomRadius", "topRadius"});
                    positiveField("bottomRadius", form.bottomRadius, One<Float>());
                    positiveField("topRadius", form.topRadius, One<Float>());
                    break;
                case FormKind::Capsule:
                    keys(found, {"type", "radius"});
                    positiveField("radius", form.radius, One<Float>());
                    break;
                case FormKind::RoundBox:
                    keys(found, {"type", "size", "rounding"});
                    field(found, "size", [&](const auto& v)
                    {
                        form.size = vector3(v, true);
                        if (anyTrue(form.size <= Zero<Float3>()))
                        {
                            fail("expected sides above 0");
                        }
                    });
                    nonNegativeField("rounding", form.rounding);
                    break;
                case FormKind::RoundedCylinder:
                    keys(found, {"type", "radius", "rounding"});
                    field(found, "radius", [&](const auto& v) { form.radius = positive(v); });
                    nonNegativeField("rounding", form.rounding);
                    break;
                case FormKind::Torus:
                    keys(found, {"type", "tubeRadius"});
                    positiveField("tubeRadius", form.tubeRadius, Half<Float>());
                    break;
                case FormKind::CappedTorus:
                    keys(found, {"type", "tubeRadius", "angle"});
                    positiveField("tubeRadius", form.tubeRadius, Half<Float>());
                    positiveField("angle", form.angle, static_cast<Float>(360));
                    break;
                case FormKind::Link:
                    keys(found, {"type", "width", "tubeRadius"});
                    positiveField("width", form.width, Two<Float>());
                    positiveField("tubeRadius", form.tubeRadius, Half<Float>());
                    break;
                case FormKind::Pyramid:
                    keys(found, {"type", "bottomSize", "topSize"});
                    field(found, "bottomSize", [&](const auto& v) { form.bottomSize = sides(v); });
                    field(found, "topSize", [&](const auto& v) { form.topSize = sides(v); });
                    break;
                case FormKind::TubePath:
                    keys(found, {"type", "points", "tubeRadius"});
                    field(found, "points", [&](const auto& v) { form.path = pathPoints(v); });
                    field(found, "tubeRadius", [&](const auto& v) { form.tubeRadius = positive(v); });
                    break;
                case FormKind::Lathe:
                    keys(found, {"type", "profile", "smoothing"});
                    field(found, "profile", [&](const auto& v) { form.profile = profile(v); });
                    field(found, "smoothing", [&](const auto& v)
                    {
                        form.smoothing = number(v);
                        if (!(form.smoothing >= Zero<Float>() && form.smoothing <= static_cast<Float>(180)))
                        {
                            fail("expected a number from 0 to 180");
                        }
                    });
                    break;
                case FormKind::Goursat:
                    keys(found, {"type", "hollowness"});
                    field(found, "hollowness", [&](const auto& v)
                    {
                        using raytracer::Goursat;
                        form.hollowness = number(v);
                        if (!(form.hollowness >= Goursat::MinHollowness && form.hollowness <= Goursat::MaxHollowness))
                        {
                            fail(std::format(
                                "expected a number from {:g} to {:g}", Goursat::MinHollowness, Goursat::MaxHollowness
                            ));
                        }
                    });
                    break;
                default:
                    keys(found, {"type"});
                    break;
                }
            }

            [[nodiscard]] FormModel form(const json::value& value)
            {
                FormModel form;
                if (value.is_string())
                {
                    form = FormModel::of(enumeration(value, FormKinds));
                    if (form.kind == FormKind::Mesh)
                    {
                        fail(R"(a mesh needs an object: {"type": "mesh", "name": ...})");
                    }
                    return form;
                }
                const auto* found = object(value);
                if (!found)
                {
                    return form;
                }
                if (!found->contains("type"))
                {
                    fail("missing key 'type'");
                    return form;
                }
                field(*found, "type", [&](const auto& v) { form = FormModel::of(enumeration(v, FormKinds)); });
                switch (form.kind)
                {
                case FormKind::Box:
                    keys(*found, {"type", "mapping"});
                    field(*found, "mapping", [&](const auto& v) { form.boxMapping = enumeration(v, BoxMappings); });
                    break;
                case FormKind::Mesh:
                    keys(*found, {"type", "name", "fit"});
                    if (!found->contains("name"))
                    {
                        fail("missing key 'name' (the mesh file in data/meshes, without .off, or with .obj, .gltf or "
                             ".glb)");
                    }
                    field(*found, "name", [&](const auto& v) { form.mesh = string(v); });
                    field(*found, "fit", [&](const auto& v) { form.fit = positive(v); });
                    break;
                case FormKind::Landscape:
                    form.landscape = landscape(*found);
                    if (layerOperandCount(form) > FormModel::MaxLayerOperands)
                    {
                        fail(std::format("a landscape has at most {} cuts, their grids' copies counted",
                                         FormModel::MaxLayerOperands));
                    }
                    operandBitsFit(form);
                    break;
                case FormKind::Tree:
                    form.tree = tree(*found);
                    break;
                case FormKind::CSG:
                    keys(*found, {"type", "operation", "operands"});
                    field(*found, "operation", [&](const auto& v)
                    {
                        form.operation = enumeration(v, CSGOperations);
                    });
                    field(*found, "operands", [&](const auto& v) { form.operands = operands(v); });
                    if (csgDepth(form) > raytracer::CSGNode::MaxDepth)
                    {
                        fail(std::format("CSG forms nest at most {} deep", raytracer::CSGNode::MaxDepth));
                    }
                    operandBitsFit(form);
                    break;
                case FormKind::CSGLayer:
                    keys(*found, {"type", "positives", "cutouts"});
                    field(*found, "positives", [&](const auto& v) { form.operands = layerOperands(v); });
                    field(*found, "cutouts", [&](const auto& v) { form.cutouts = layerOperands(v); });
                    if (layerOperandCount(form) > FormModel::MaxLayerOperands)
                    {
                        fail(std::format("a CSG layer has at most {} solids, its grids' copies counted",
                                         FormModel::MaxLayerOperands));
                    }
                    operandBitsFit(form);
                    break;
                default:
                    formParameters(*found, form);
                    break;
                }
                return form;
            }

            // Whether the CSG forms within each other tell their operands apart in the bits a span has for them
            void operandBitsFit(const FormModel& form)
            {
                if (ok() && operandBits(form) > raytracer::SpanBound::OperandBits)
                {
                    fail(std::format("the CSG forms within each other need more than {} bits to tell their operands "
                                     "apart (a node takes one, a layer as many as its solids' count needs)",
                                     raytracer::SpanBound::OperandBits));
                }
            }

            // A CSG layer's positives or cutouts, each a finite solid with its placement, repeated on its grid
            [[nodiscard]] std::vector<FormOperandModel> layerOperands(const json::value& value)
            {
                std::vector<FormOperandModel> operands;
                const auto* found = array(value);
                if (!found)
                {
                    return operands;
                }
                elements(*found, [&](const auto& element)
                {
                    const auto* fields = object(element);
                    operands.push_back(fields ? layerOperand(*fields) : FormOperandModel{});
                });
                return operands;
            }

            [[nodiscard]] FormOperandModel layerOperand(const json::object& fields)
            {
                FormOperandModel operand;
                keys(fields, {"form", "placement", "material", "count", "spacing"});
                if (!fields.contains("form"))
                {
                    fail("missing key 'form'");
                }
                field(fields, "form", [&](const auto& v)
                {
                    operand.form = form(v);
                    if (operand.form.kind == FormKind::Plane || operand.form.kind == FormKind::Disc
                        || operand.form.kind == FormKind::Tree)
                    {
                        fail("a layer's operand is a finite solid: not a plane, a disc or a tree");
                    }
                });
                field(fields, "placement", [&](const auto& v) { operand.placement = operandPlacement(v); });
                field(fields, "material", [&](const auto& v) { operand.material = material(v); });
                field(fields, "count", [&](const auto& v)
                {
                    const auto* counts = v.if_array();
                    if (!counts || counts->size() != operand.count.size())
                    {
                        fail("expected an array of 3 whole numbers, the copies along x, y and z");
                        return;
                    }
                    for (auto index = Zero<ASizeT>(); index < operand.count.size(); ++index)
                    {
                        Scope scope{*this, "[" + std::to_string(index) + "]"};
                        operand.count[index] =
                            integer((*counts)[index], 1, static_cast<int>(FormModel::MaxLayerOperands));
                    }
                });
                field(fields, "spacing", [&](const auto& v) { operand.spacing = vector3(v, false); });
                return operand;
            }

            // A CSG form's two operands, each a solid with its placement
            [[nodiscard]] std::vector<FormOperandModel> operands(const json::value& value)
            {
                std::vector<FormOperandModel> operands;
                const auto* found = array(value);
                if (!found)
                {
                    return operands;
                }
                // (none: a form that a model built in code has not filled yet, which is written so and compiles to none)
                if (!found->empty() && found->size() != Two<ASizeT>())
                {
                    fail("expected two operands (the first the one a difference keeps), or none");
                    return operands;
                }
                elements(*found, [&](const auto& element)
                {
                    FormOperandModel operand;
                    if (const auto* fields = object(element))
                    {
                        keys(*fields, {"form", "placement", "material"});
                        if (!fields->contains("form"))
                        {
                            fail("missing key 'form'");
                        }
                        field(*fields, "form", [&](const auto& v)
                        {
                            operand.form = form(v);
                            if (operand.form.kind == FormKind::Disc || operand.form.kind == FormKind::Tree)
                            {
                                fail("an operand is a solid: not a disc or a tree");
                            }
                        });
                        field(*fields, "placement", [&](const auto& v) { operand.placement = operandPlacement(v); });
                        field(*fields, "material", [&](const auto& v) { operand.material = material(v); });
                    }
                    operands.push_back(std::move(operand));
                });
                return operands;
            }

            // An operand's placement: in the form's space, where there is no ground
            [[nodiscard]] PlacementModel operandPlacement(const json::value& value)
            {
                auto operand = placement(value);
                if (operand.anchor == Anchor::Ground)
                {
                    fail("an operand can't stand on the ground: its anchor is center or bottom");
                }
                return operand;
            }

            [[nodiscard]] PlacementModel placement(const json::value& value)
            {
                PlacementModel placement;
                const auto* found = object(value);
                if (!found)
                {
                    return placement;
                }
                keys(*found, {"scale", "rotation", "translation", "anchor"});
                field(*found, "scale", [&](const auto& v)
                {
                    placement.scale = vector3(v, true);
                    if (anyTrue(placement.scale == Zero<Float3>()))
                    {
                        fail("expected a scale other than 0 (an object needs some size along every axis)");
                    }
                });
                field(*found, "rotation", [&](const auto& v) { placement.rotation = vector3(v, false); });
                field(*found, "translation", [&](const auto& v) { placement.translation = vector3(v, false); });
                field(*found, "anchor", [&](const auto& v) { placement.anchor = enumeration(v, Anchors); });
                return placement;
            }

            [[nodiscard]] TextureTransformModel textureTransform(const json::value& value)
            {
                TextureTransformModel transform;
                const auto* found = object(value);
                if (!found)
                {
                    return transform;
                }
                keys(*found, {"scale", "rotation", "translation"});
                field(*found, "scale", [&](const auto& v) { transform.scale = vector2(v, true); });
                field(*found, "rotation", [&](const auto& v) { transform.rotation = number(v); });
                field(*found, "translation", [&](const auto& v) { transform.translation = vector2(v, false); });
                return transform;
            }

            // The materials by the names of the mesh's that they replace
            [[nodiscard]] std::vector<MeshMaterialModel> meshMaterials(const json::value& value)
            {
                std::vector<MeshMaterialModel> materials;
                if (const auto* named = object(value))
                {
                    for (const auto& member : *named)
                    {
                        Scope scope{*this, std::string{view(member.key())}};
                        materials.push_back({std::string{view(member.key())}, material(member.value())});
                    }
                }
                return materials;
            }

            // A kind of plant on a landscape
            [[nodiscard]] PlantsModel plants(const json::value& value)
            {
                PlantsModel plants;
                const auto* found = object(value);
                if (!found)
                {
                    return plants;
                }
                keys(*found, {"name", "form", "material", "materials", "seed", "variants", "density", "spacing", "size",
                              "height", "slope", "dead"});
                if (!found->contains("form"))
                {
                    fail("missing key 'form'");
                }
                field(*found, "name", [&](const auto& v) { plants.name = string(v); });
                field(*found, "form", [&](const auto& v)
                {
                    plants.plant.form = form(v);
                    if (plants.plant.form.kind == FormKind::Plane || plants.plant.form.kind == FormKind::Landscape)
                    {
                        fail("a plant is a finite form: not a plane or a landscape");
                    }
                });
                field(*found, "material", [&](const auto& v) { plants.plant.material = material(v); });
                field(*found, "materials", [&](const auto& v) { plants.plant.meshMaterials = meshMaterials(v); });
                field(*found, "seed", [&](const auto& v) { plants.seed = integer(v, 0, PlantsModel::MaxSeed); });
                if (found->contains("variants") && plants.plant.form.kind != FormKind::Tree)
                {
                    fail("only trees have 'variants'");
                }
                field(*found, "variants",
                      [&](const auto& v) { plants.variants = integer(v, 1, PlantsModel::MaxVariants); });
                if (found->contains("dead") && plants.plant.form.kind != FormKind::Tree)
                {
                    fail("only trees have 'dead' ones");
                }
                field(*found, "dead", [&](const auto& v) { plants.dead = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "density", [&](const auto& v) { plants.density = nonNegative(v); });
                field(*found, "spacing", [&](const auto& v) { plants.spacing = nonNegative(v); });
                field(*found, "size", [&](const auto& v)
                {
                    const auto sizes = vector2(v, true);
                    if (!allTrue(sizes > Zero<Float2>()) || x(sizes) > y(sizes))
                    {
                        fail("expected the least and the largest size, above 0");
                    }
                    plants.leastSize = x(sizes);
                    plants.mostSize = y(sizes);
                });
                field(*found, "height", [&](const auto& v) { heightLimits(v, plants.lowest, plants.highest); });
                field(*found, "slope", [&](const auto& v)
                {
                    const auto limits = vector2(v, false);
                    if (anyTrue(limits < Zero<Float2>()) || anyTrue(limits > Float2(static_cast<Float>(90))))
                    {
                        fail("expected the flattest and the steepest slope in degrees, from 0 to 90");
                    }
                    plants.flattest = x(limits);
                    plants.steepest = y(limits);
                });
                return plants;
            }

            [[nodiscard]] ObjectModel sceneObject(const json::value& value)
            {
                ObjectModel model{};
                const auto* found = object(value);
                if (!found)
                {
                    return model;
                }
                keys(
                    *found, {"name", "description", "form", "placement", "material", "materials", "textureTransform",
                             "temperature", "plants", "storm"}
                );
                if (!found->contains("form"))
                {
                    fail("missing key 'form'");
                }
                field(*found, "name", [&](const auto& v) { model.name = string(v); });
                field(*found, "description", [&](const auto& v) { model.description = string(v); });
                field(*found, "form", [&](const auto& v) { model.form = form(v); });
                field(*found, "placement", [&](const auto& v) { model.placement = placement(v); });
                field(*found, "material", [&](const auto& v) { model.material = material(v); });
                field(*found, "materials", [&](const auto& v) { model.meshMaterials = meshMaterials(v); });
                field(*found, "textureTransform", [&](const auto& v) { model.textureTransform = textureTransform(v); });
                field(*found, "temperature", [&](const auto& v) { model.temperature = objectTemperature(v); });
                if (found->contains("plants") && model.form.kind != FormKind::Landscape)
                {
                    fail("only a landscape has 'plants'");
                }
                if (found->contains("storm") && model.form.kind != FormKind::Landscape)
                {
                    fail("only a landscape has a 'storm' (a tree has its own in its form's 'condition')");
                }
                field(*found, "storm", [&](const auto& v) { model.storm = storm(v); });
                field(*found, "plants", [&](const auto& v)
                {
                    if (const auto* kinds = array(v))
                    {
                        elements(*kinds, [&](const auto& each) { model.plants.push_back(plants(each)); });
                    }
                });
                return model;
            }

            [[nodiscard]] UInt_32 faces(const json::value& value)
            {
                if (value.is_string())
                {
                    if (string(value) != "all")
                    {
                        fail("expected 'all' or an array of faces");
                    }
                    return LightModel::AllFaces;
                }
                auto mask = 0u;
                if (const auto* found = array(value))
                {
                    elements(*found, [&](const auto& face)
                    {
                        const auto name = string(face);
                        const auto known = std::ranges::find(FaceNames, std::string_view{name});
                        if (known == FaceNames.end())
                        {
                            fail("unknown face '" + name + "' (expected '-x', '+x', '-y', '+y', '-z' or '+z')");
                            return;
                        }
                        mask |= 1u << static_cast<unsigned>(known - FaceNames.begin());
                    });
                }
                return mask;
            }

            // A photometric light's opening: its profile's at a scale, or a rectangle or an ellipse of a size
            [[nodiscard]] PhotometricOpeningModel photometricOpening(const json::value& value)
            {
                PhotometricOpeningModel opening;
                const auto* found = object(value);
                if (!found)
                {
                    return opening;
                }
                if (!found->contains("shape"))
                {
                    fail("missing key 'shape'");
                    return opening;
                }
                field(*found, "shape", [&](const auto& v) { opening.kind = enumeration(v, OpeningShapes); });
                if (opening.kind == PhotometricOpeningKind::Profile)
                {
                    keys(*found, {"shape", "scale", "glow"});
                    field(*found, "scale", [&](const auto& v) { opening.scale = positive(v); });
                }
                else
                {
                    keys(*found, {"shape", "size", "height", "glow"});
                    field(*found, "size", [&](const auto& v)
                    {
                        opening.size = vector2(v, true);
                        if (!allTrue(opening.size > Zero<Float2>()))
                        {
                            fail("expected sizes above 0");
                        }
                    });
                    // an ellipsoid has a height: the default opening's size
                    if (opening.kind == PhotometricOpeningKind::Ellipsoid)
                    {
                        opening.height = x(PhotometricOpeningModel{}.size);
                        field(*found, "height", [&](const auto& v) { opening.height = positive(v); });
                    }
                    else
                    {
                        field(*found, "height", [&](const auto& v) { opening.height = nonNegative(v); });
                    }
                }
                field(*found, "glow", [&](const auto& v) { opening.glow = nonNegative(v); });
                return opening;
            }

            // A spot light's emitter or shutter, from the outline's defaults: a disc's radius or a rectangle's size
            [[nodiscard]] SpotOutlineModel spotOutline(const json::value& value, SpotOutlineModel outline)
            {
                const auto* found = object(value);
                if (!found)
                {
                    return outline;
                }
                field(*found, "shape", [&](const auto& v) { outline.shape = enumeration(v, SpotShapes); });
                if (outline.shape == SpotOutlineShape::Disc)
                {
                    keys(*found, {"shape", "radius"});
                    field(*found, "radius", [&](const auto& v) { outline.radius = nonNegative(v); });
                }
                else
                {
                    keys(*found, {"shape", "size"});
                    field(*found, "size", [&](const auto& v)
                    {
                        outline.size = vector2(v, true);
                        if (!allTrue(outline.size >= Zero<Float2>()))
                        {
                            fail("expected sizes of at least 0");
                        }
                    });
                }
                return outline;
            }

            // A light's images: a box light's per face, a disc or tube light's one, and what they do to the light
            [[nodiscard]] LightTextureModel lightTexture(const json::value& value, const bool box)
            {
                LightTextureModel texture;
                const auto* found = object(value);
                if (!found)
                {
                    return texture;
                }
                if (box)
                {
                    keys(*found, {"faces", "mode", "rotation"});
                    if (!found->contains("faces"))
                    {
                        fail("missing key 'faces'");
                        return texture;
                    }
                    field(*found, "faces", [&](const auto& v)
                    {
                        const auto* named = object(v);
                        if (!named)
                        {
                            return;
                        }
                        for (const auto& member : *named)
                        {
                            Scope scope{*this, std::string{view(member.key())}};
                            const auto known = std::ranges::find(FaceNames, view(member.key()));
                            if (known == FaceNames.end())
                            {
                                fail("unknown face (expected '-x', '+x', '-y', '+y', '-z' or '+z')");
                                continue;
                            }
                            texture.faces[static_cast<ASizeT>(known - FaceNames.begin())] = string(member.value());
                        }
                    });
                }
                else
                {
                    keys(*found, {"image", "mode", "rotation"});
                    if (!found->contains("image"))
                    {
                        fail("missing key 'image'");
                        return texture;
                    }
                    field(*found, "image", [&](const auto& v) { texture.image = string(v); });
                }
                field(*found, "mode", [&](const auto& v) { texture.mode = enumeration(v, LightTextureModes); });
                field(*found, "rotation", [&](const auto& v) { texture.rotation = number(v); });
                return texture;
            }

            // A spot light's gobo: its image (required), its plane and its rotation
            [[nodiscard]] SpotGoboModel gobo(const json::value& value)
            {
                SpotGoboModel gobo;
                const auto* found = object(value);
                if (!found)
                {
                    return gobo;
                }
                keys(*found, {"texture", "plane", "rotation"});
                if (!found->contains("texture"))
                {
                    fail("missing key 'texture'");
                    return gobo;
                }
                field(*found, "texture", [&](const auto& v) { gobo.texture = string(v); });
                field(*found, "plane", [&](const auto& v) { gobo.plane = enumeration(v, GoboPlanes); });
                field(*found, "rotation", [&](const auto& v) { gobo.rotation = number(v); });
                return gobo;
            }

            // A spot light's barn doors: their opening's size and its distance in front of the shutter
            [[nodiscard]] SpotBarnDoorsModel barnDoors(const json::value& value)
            {
                SpotBarnDoorsModel doors;
                const auto* found = object(value);
                if (!found)
                {
                    return doors;
                }
                keys(*found, {"size", "distance"});
                field(*found, "size", [&](const auto& v)
                {
                    doors.size = vector2(v, true);
                    if (!allTrue(doors.size >= Zero<Float2>()))
                    {
                        fail("expected sizes of at least 0");
                    }
                });
                field(*found, "distance", [&](const auto& v) { doors.distance = nonNegative(v); });
                return doors;
            }

            // A spot light's filter: its name, or a honeycomb with its cut-off angle
            void spotFilter(const json::value& value, SpotModel& spot)
            {
                if (value.is_string())
                {
                    spot.filter = enumeration(value, SpotFilters);
                    return;
                }
                const auto* found = object(value);
                if (!found)
                {
                    return;
                }
                keys(*found, {"type", "cutoffAngle"});
                if (!found->contains("type"))
                {
                    fail("missing key 'type'");
                    return;
                }
                field(*found, "type", [&](const auto& v) { spot.filter = enumeration(v, SpotFilters); });
                field(*found, "cutoffAngle", [&](const auto& v)
                {
                    spot.cutoffAngle = positive(v);
                    if (!(spot.cutoffAngle < static_cast<Float>(90)))
                    {
                        fail("expected an angle below 90 degrees");
                    }
                });
            }

            [[nodiscard]] LightModel light(const json::value& value)
            {
                LightModel light{};
                const auto* found = object(value);
                if (!found)
                {
                    return light;
                }
                if (!found->contains("type"))
                {
                    fail("missing key 'type'");
                    return light;
                }
                field(*found, "type", [&](const auto& v) { light.type = enumeration(v, LightTypes); });
                switch (light.type)
                {
                case LightType::Point:
                    keys(*found, {"name", "description", "type", "position", "color", "brightness", "gel",
                          "efficacy"});
                    break;
                case LightType::Sphere:
                    keys(*found, {"name", "description", "type", "position", "color", "brightness", "gel", "radius",
                          "efficacy", "temperature"});
                    break;
                case LightType::Box:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "color", "brightness", "gel", "size", "rotation",
                         "faces", "texture", "honeycomb", "falloff", "efficacy", "temperature"}
                    );
                    break;
                case LightType::Directional:
                    keys(
                        *found,
                        {"name", "description", "type", "direction", "angularRadius", "showsDisc", "anchor", "color",
                         "brightness", "gel"}
                    );
                    break;
                case LightType::Disc:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "rotation", "radius", "twoSided", "color",
                         "brightness", "gel", "texture", "honeycomb", "falloff", "efficacy", "temperature"}
                    );
                    break;
                case LightType::Tube:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "rotation", "radius", "length", "color",
                         "brightness", "gel", "texture", "honeycomb", "falloff", "efficacy", "temperature"}
                    );
                    break;
                case LightType::Form:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "form", "scale", "rotation", "color", "brightness",
                         "gel", "texture", "falloff", "efficacy", "temperature"}
                    );
                    if (!found->contains("form"))
                    {
                        fail("missing key 'form'");
                    }
                    break;
                case LightType::Photometric:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "target", "roll", "profile", "opening", "color",
                         "brightness", "gel", "efficacy", "temperature"}
                    );
                    break;
                case LightType::Spot:
                    keys(
                        *found,
                        {"name", "description", "type", "position", "target", "roll", "emitter", "shutter", "length",
                         "focus", "barnDoors", "tilt", "filter", "gobo", "reflector", "housing", "color",
                         "brightness", "gel", "efficacy", "temperature"}
                    );
                    break;
                }
                field(*found, "name", [&](const auto& v) { light.name = string(v); });
                field(*found, "description", [&](const auto& v) { light.description = string(v); });
                field(*found, "position", [&](const auto& v) { light.position = vector3(v, false); });
                field(*found, "direction", [&](const auto& v) { light.direction = vector3(v, false); });
                field(*found, "angularRadius", [&](const auto& v) { light.angularRadius = nonNegative(v); });
                field(*found, "showsDisc", [&](const auto& v) { light.showsDisc = boolean(v); });
                field(*found, "anchor", [&](const auto& v) { light.anchor = vector3(v, false); });
                field(*found, "color", [&](const auto& v) { light.color = color(v); });
                field(*found, "brightness", [&](const auto& v) { light.brightness = nonNegative(v); });
                field(*found, "gel", [&](const auto& v) { light.gel = color(v); });
                field(*found, "radius", [&](const auto& v) { light.radius = positive(v); });
                field(*found, "size", [&](const auto& v) { light.size = vector3(v, true); });
                field(*found, "rotation", [&](const auto& v) { light.rotation = vector3(v, false); });
                field(*found, "faces", [&](const auto& v) { light.emittingFaces = faces(v); });
                field(*found, "texture", [&](const auto& v)
                {
                    light.texture = lightTexture(v, light.type == LightType::Box);
                });
                field(*found, "honeycomb", [&](const auto& v)
                {
                    light.honeycomb = positive(v);
                    if (!(light.honeycomb < static_cast<Float>(90)))
                    {
                        fail("expected an angle below 90 degrees");
                    }
                });
                field(*found, "falloff", [&](const auto& v) { light.falloff = nonNegative(v); });
                field(*found, "efficacy", [&](const auto& v) { light.efficacy = positive(v); });
                field(*found, "temperature", [&](const auto& v) { light.temperature = temperature(v); });
                field(*found, "target", [&](const auto& v) { light.target = vector3(v, false); });
                field(*found, "roll", [&](const auto& v) { light.roll = number(v); });
                field(*found, "emitter", [&](const auto& v) { light.spot.emitter = spotOutline(v, light.spot.emitter); });
                field(*found, "shutter", [&](const auto& v) { light.spot.shutter = spotOutline(v, light.spot.shutter); });
                field(*found, "length", [&](const auto& v)
                {
                    (light.type == LightType::Tube ? light.length : light.spot.length) = nonNegative(v);
                });
                field(*found, "twoSided", [&](const auto& v) { light.twoSided = boolean(v); });
                field(*found, "form", [&](const auto& v)
                {
                    light.form = form(v);
                    if (light.form.kind == FormKind::Plane)
                    {
                        fail("a plane can't be a light: it has no end");
                    }
                });
                field(*found, "scale", [&](const auto& v)
                {
                    light.scale = vector3(v, true);
                    if (anyTrue(light.scale <= Zero<Float3>()))
                    {
                        fail("expected a scale above 0");
                    }
                });
                field(*found, "profile", [&](const auto& v) { light.profile = string(v); });
                field(*found, "opening", [&](const auto& v) { light.opening = photometricOpening(v); });
                field(*found, "focus", [&](const auto& v) { light.spot.focus = positive(v); });
                field(*found, "barnDoors", [&](const auto& v) { light.spot.barnDoors = barnDoors(v); });
                field(*found, "tilt", [&](const auto& v)
                {
                    light.spot.tilt = vector2(v, false);
                    if (!allTrue(abs(light.spot.tilt) < Float2(static_cast<Float>(90))))
                    {
                        fail("expected angles below 90 degrees");
                    }
                });
                field(*found, "filter", [&](const auto& v) { spotFilter(v, light.spot); });
                field(*found, "gobo", [&](const auto& v) { light.spot.gobo = gobo(v); });
                field(*found, "reflector", [&](const auto& v) { light.spot.reflector = color(v); });
                field(*found, "housing", [&](const auto& v) { light.spot.housing = boolean(v); });
                return light;
            }

            [[nodiscard]] PortalModel portal(const json::value& value)
            {
                PortalModel portal;
                const auto* found = object(value);
                if (!found)
                {
                    return portal;
                }
                keys(*found, {"name", "position", "rotation", "size"});
                // where it is and how large: a portal has no place of its own to start from
                for (const auto* name : {"position", "size"})
                {
                    if (!found->contains(name))
                    {
                        fail("missing key '" + std::string{name} + "'");
                        return portal;
                    }
                }
                field(*found, "name", [&](const auto& v) { portal.name = string(v); });
                field(*found, "position", [&](const auto& v) { portal.position = vector3(v, false); });
                field(*found, "rotation", [&](const auto& v) { portal.rotation = vector3(v, false); });
                field(*found, "size", [&](const auto& v)
                {
                    const auto* sizes = array(v);
                    if (!sizes || sizes->size() != 2)
                    {
                        fail("expected an array of 2 numbers");
                        return;
                    }
                    Float width{};
                    Float height{};
                    {
                        Scope scope{*this, "[0]"};
                        width = positive((*sizes)[0]);
                    }
                    {
                        Scope scope{*this, "[1]"};
                        height = positive((*sizes)[1]);
                    }
                    portal.size = Float2(width, height);
                });
                return portal;
            }

            [[nodiscard]] StarsModel stars(const json::value& value)
            {
                StarsModel stars;
                const auto* found = object(value);
                if (!found)
                {
                    return stars;
                }
                keys(*found, {"seed", "brightness", "galaxy", "galaxyTilt", "galaxyNode", "galaxyCenter"});
                field(*found, "seed", [&](const auto& v) { stars.seed = integer(v, 0, StarsModel::MaxSeed); });
                field(*found, "brightness", [&](const auto& v) { stars.brightness = nonNegative(v); });
                field(*found, "galaxy", [&](const auto& v) { stars.galaxy = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "galaxyTilt", [&](const auto& v)
                {
                    stars.galaxyTilt = within(v, Zero<Float>(), static_cast<Float>(180));
                });
                field(*found, "galaxyNode", [&](const auto& v) { stars.galaxyNode = number(v); });
                field(*found, "galaxyCenter", [&](const auto& v) { stars.galaxyCenter = number(v); });
                return stars;
            }

            [[nodiscard]] CloudsModel clouds(const json::value& value)
            {
                CloudsModel clouds;
                const auto* found = object(value);
                if (!found)
                {
                    return clouds;
                }
                keys(*found, {"name", "kind", "seed", "cover", "height", "thickness", "size", "distance", "rain",
                              "windSpeed", "windDirection"});
                // (the kind first: the others' defaults are its own)
                field(*found, "kind", [&](const auto& v) { clouds = CloudsModel::of(enumeration(v, CloudKinds)); });
                field(*found, "name", [&](const auto& v) { clouds.name = string(v); });
                field(*found, "seed", [&](const auto& v) { clouds.seed = integer(v, 0, CloudsModel::MaxSeed); });
                field(*found, "cover", [&](const auto& v) { clouds.cover = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "height", [&](const auto& v) { clouds.height = nonNegative(v); });
                field(*found, "thickness", [&](const auto& v) { clouds.thickness = positive(v); });
                field(*found, "size", [&](const auto& v) { clouds.size = positive(v); });
                field(*found, "distance", [&](const auto& v) { clouds.distance = positive(v); });
                field(*found, "rain", [&](const auto& v) { clouds.rain = nonNegative(v); });
                field(*found, "windSpeed", [&](const auto& v) { clouds.windSpeed = nonNegative(v); });
                field(*found, "windDirection", [&](const auto& v) { clouds.windDirection = number(v); });
                return clouds;
            }

            // An orbit's values beside what circles it: all but the distance only where the orbit is the object's own
            void orbit(const json::object& found, OrbitModel& orbit)
            {
                field(found, "distance", [&](const auto& v) { orbit.distance = positive(v); });
                field(found, "period", [&](const auto& v) { orbit.period = positive(v); });
                field(found, "inclination", [&](const auto& v)
                {
                    orbit.inclination = within(v, Zero<Float>(), static_cast<Float>(180));
                });
                field(found, "node", [&](const auto& v) { orbit.node = number(v); });
                field(found, "start", [&](const auto& v) { orbit.start = number(v); });
                field(found, "eccentricity", [&](const auto& v)
                {
                    orbit.eccentricity = nonNegative(v);
                    if (!(orbit.eccentricity < One<Float>()))
                    {
                        fail("expected a number below 1");
                    }
                });
                field(found, "nearest", [&](const auto& v) { orbit.nearest = number(v); });
            }

            // The sun that the planet circles (first), whose orbit is the planet's own, or a further one
            [[nodiscard]] SunModel sun(const json::value& value, const bool first)
            {
                auto sun = first ? SunModel::earths() : SunModel{};
                const auto* found = object(value);
                if (!found)
                {
                    return sun;
                }
                if (first)
                {
                    keys(*found, {"name", "temperature", "radius", "brightness", "distance", "period", "start",
                                  "eccentricity", "nearest"});
                }
                else
                {
                    keys(*found, {"name", "temperature", "radius", "brightness", "distance", "period", "inclination",
                                  "node", "start", "eccentricity", "nearest"});
                    if (!found->contains("distance") || !found->contains("period"))
                    {
                        fail("a further sun needs its 'distance' and its 'period' around the first one");
                    }
                }
                field(*found, "name", [&](const auto& v) { sun.name = string(v); });
                field(*found, "temperature", [&](const auto& v) { sun.temperature = positive(v); });
                field(*found, "radius", [&](const auto& v) { sun.radius = positive(v); });
                field(*found, "brightness", [&](const auto& v) { sun.brightness = nonNegative(v); });
                orbit(*found, sun.orbit);
                return sun;
            }

            [[nodiscard]] RingsModel rings(const json::value& value)
            {
                RingsModel rings;
                if (const auto* found = object(value))
                {
                    keys(*found, {"inner", "outer", "color", "opacity"});
                    field(*found, "inner", [&](const auto& v) { rings.inner = positive(v); });
                    field(*found, "outer", [&](const auto& v) { rings.outer = positive(v); });
                    field(*found, "color", [&](const auto& v) { rings.color = color(v); });
                    field(*found, "opacity", [&](const auto& v)
                    {
                        rings.opacity = within(v, Zero<Float>(), One<Float>());
                    });
                }
                return rings;
            }

            [[nodiscard]] CelestialBodyModel celestialBody(const json::value& value)
            {
                using raytracer::sky::SurfaceKind;
                CelestialBodyModel body;
                const auto* found = object(value);
                if (!found)
                {
                    return body;
                }
                // (the surface first: it says which values there are)
                field(*found, "surface", [&](const auto& v) { body.surface = enumeration(v, SurfaceKinds); });
                if (body.surface == SurfaceKind::Rock)
                {
                    keys(*found, {"name", "around", "distance", "period", "inclination", "node", "start",
                                  "eccentricity", "nearest", "radius", "surface", "color", "seed", "brightness",
                                  "plains", "craters", "axialTilt", "rotationPeriod", "rings"});
                }
                else
                {
                    keys(*found, {"name", "around", "distance", "period", "inclination", "node", "start",
                                  "eccentricity", "nearest", "radius", "surface", "color", "seed", "brightness",
                                  "bands", "turbulence", "axialTilt", "rotationPeriod", "rings"});
                }
                const auto share = [&](const auto& v) { return within(v, Zero<Float>(), One<Float>()); };
                field(*found, "name", [&](const auto& v) { body.name = string(v); });
                field(*found, "around", [&](const auto& v) { body.around = enumeration(v, OrbitCenters); });
                orbit(*found, body.orbit);
                field(*found, "radius", [&](const auto& v) { body.radius = positive(v); });
                field(*found, "color", [&](const auto& v) { body.color = color(v); });
                field(*found, "seed", [&](const auto& v) { body.seed = integer(v, 0, StarsModel::MaxSeed); });
                field(*found, "brightness", [&](const auto& v) { body.brightness = nonNegative(v); });
                field(*found, "plains", [&](const auto& v) { body.plains = share(v); });
                field(*found, "craters", [&](const auto& v) { body.craters = share(v); });
                field(*found, "bands", [&](const auto& v) { body.bands = share(v); });
                field(*found, "turbulence", [&](const auto& v) { body.turbulence = share(v); });
                field(*found, "axialTilt", [&](const auto& v)
                {
                    body.axialTilt = within(v, Zero<Float>(), static_cast<Float>(180));
                });
                field(*found, "rotationPeriod", [&](const auto& v) { body.rotationPeriod = nonNegative(v); });
                field(*found, "rings", [&](const auto& v) { body.rings = rings(v); });
                return body;
            }

            [[nodiscard]] BackgroundModel background(const json::value& value)
            {
                BackgroundModel background;
                const auto* found = object(value);
                if (!found)
                {
                    return background;
                }
                keys(*found, {"color", "brightness", "environmentLight", "environment", "sky", "portals"});
                // a colour's brightness beside it, an image's and a sky's inside theirs; portals for these two, and for
                // a colour and a sky without air that light as an environment light
                const auto kinds = found->size() - (found->contains("brightness") ? 1 : 0)
                    - (found->contains("environmentLight") ? 1 : 0) - (found->contains("portals") ? 1 : 0);
                if (kinds != 1 || (found->contains("brightness") && !found->contains("color")))
                {
                    fail("expected one of 'color' (with a 'brightness'), 'environment' or 'sky'");
                    return background;
                }
                const auto* const skyValue = found->if_contains("sky");
                const auto* const air =
                    skyValue && skyValue->is_object() ? skyValue->get_object().if_contains("air") : nullptr;
                const auto airless = air && air->is_bool() && !air->get_bool();
                if (found->contains("environmentLight") && !found->contains("color") && !airless)
                {
                    fail("'environmentLight' needs a 'color' or a 'sky' without 'air'");
                    return background;
                }
                field(*found, "environmentLight", [&](const auto& v) { background.environmentLight = boolean(v); });
                if (found->contains("portals") && (found->contains("color") || airless) && !background.environmentLight)
                {
                    fail("'portals' need an 'environment', a 'sky' with air or an 'environmentLight'");
                    return background;
                }
                field(*found, "portals", [&](const auto& v)
                {
                    if (const auto* portals = array(v))
                    {
                        elements(*portals, [&](const auto& p) { background.portals.push_back(portal(p)); });
                    }
                });
                field(*found, "color", [&](const auto& v) { background.color = color(v); });
                field(*found, "brightness", [&](const auto& v) { background.brightness = nonNegative(v); });
                field(*found, "environment", [&](const auto& v)
                {
                    background.kind = BackgroundKind::Environment;
                    const auto* environment = object(v);
                    if (!environment)
                    {
                        return;
                    }
                    keys(*environment, {"texture", "projection", "horizonRadius", "rotation", "brightness"});
                    if (!environment->contains("texture"))
                    {
                        fail("missing key 'texture'");
                    }
                    field(*environment, "texture", [&](const auto& t) { background.texture = string(t); });
                    field(*environment, "projection", [&](const auto& p) { background.projection = enumeration(p, Projections); });
                    field(*environment, "horizonRadius", [&](const auto& r) { background.horizonRadius = positive(r); });
                    field(*environment, "rotation", [&](const auto& r) { background.rotation = vector3(r, false); });
                    field(*environment, "brightness", [&](const auto& b) { background.brightness = nonNegative(b); });
                });
                field(*found, "sky", [&](const auto& v)
                {
                    background.kind = BackgroundKind::Sky;
                    const auto* sky = object(v);
                    if (!sky)
                    {
                        return;
                    }
                    keys(*sky, {"latitude", "day", "time", "axialTilt", "north", "turbidity", "ground", "brightness",
                                "air", "sun", "suns", "bodies", "stars", "airglow", "clouds"});
                    field(*sky, "latitude", [&](const auto& l)
                    {
                        background.latitude = within(l, static_cast<Float>(-90), static_cast<Float>(90));
                    });
                    field(*sky, "day", [&](const auto& d)
                    {
                        background.day = number(d);
                        if (!(background.day >= One<Float>()))
                        {
                            fail("expected a number of at least 1");
                        }
                    });
                    field(*sky, "time", [&](const auto& t)
                    {
                        background.time = within(t, Zero<Float>(), static_cast<Float>(24));
                    });
                    field(*sky, "axialTilt", [&](const auto& a)
                    {
                        background.axialTilt = within(a, Zero<Float>(), static_cast<Float>(180));
                    });
                    field(*sky, "north", [&](const auto& n) { background.north = number(n); });
                    field(*sky, "turbidity", [&](const auto& t)
                    {
                        background.turbidity = within(t, One<Float>(), static_cast<Float>(10));
                    });
                    field(*sky, "ground", [&](const auto& g) { background.ground = color(g); });
                    field(*sky, "brightness", [&](const auto& b) { background.brightness = nonNegative(b); });
                    field(*sky, "air", [&](const auto& a) { background.air = boolean(a); });
                    field(*sky, "sun", [&](const auto& s) { background.sun = sun(s, true); });
                    field(*sky, "suns", [&](const auto& s)
                    {
                        if (const auto* suns = array(s))
                        {
                            elements(*suns, [&](const auto& item) { background.suns.push_back(sun(item, false)); });
                        }
                    });
                    field(*sky, "bodies", [&](const auto& b)
                    {
                        if (const auto* bodies = array(b))
                        {
                            elements(*bodies, [&](const auto& item)
                            {
                                background.bodies.push_back(celestialBody(item));
                            });
                        }
                    });
                    field(*sky, "stars", [&](const auto& s) { background.stars = stars(s); });
                    field(*sky, "airglow", [&](const auto& a) { background.airglow = nonNegative(a); });
                    if (sky->contains("clouds") && !background.air)
                    {
                        fail("'clouds' need 'air'");
                        return;
                    }
                    field(*sky, "clouds", [&](const auto& c)
                    {
                        if (const auto* layers = array(c))
                        {
                            elements(*layers, [&](const auto& item) { background.clouds.push_back(clouds(item)); });
                        }
                    });
                });
                return background;
            }

            // The device around the sensor, by the values that its kind has
            [[nodiscard]] DeviceModel device(const json::value& value, const raytracer::spectral::Sensor sensor)
            {
                DeviceModel device;
                const auto* const found = object(value);
                if (!found)
                {
                    return device;
                }
                if (!hasDevice(sensor))
                {
                    fail("only an image intensifier and a thermal camera have a 'device'");
                }
                else if (isIntensifier(sensor))
                {
                    keys(*found, {"signalToNoise", "resolution", "haloDiameter", "exposureTime", "roundWindow"});
                    field(*found, "signalToNoise", [&](const auto& v) { device.signalToNoise = positive(v); });
                    field(*found, "resolution", [&](const auto& v) { device.resolution = positive(v); });
                    field(*found, "haloDiameter", [&](const auto& v) { device.haloDiameter = nonNegative(v); });
                    field(*found, "exposureTime", [&](const auto& v) { device.exposureTime = positive(v); });
                    field(*found, "roundWindow", [&](const auto& v) { device.roundWindow = boolean(v); });
                }
                else
                {
                    keys(*found, {"pixels", "noise"});
                    field(*found, "pixels", [&](const auto& v) { device.pixels = positive(v); });
                    field(*found, "noise", [&](const auto& v) { device.noise = nonNegative(v); });
                }
                return device;
            }

            [[nodiscard]] LensModel lens(const json::value& value)
            {
                LensModel lens;
                if (const auto* found = object(value))
                {
                    keys(*found, {"fNumber", "focusDistance", "sensorWidth", "blades", "diffraction"});
                    field(*found, "diffraction", [&](const auto& v) { lens.diffraction = boolean(v); });
                    field(*found, "fNumber", [&](const auto& v) { lens.fNumber = positive(v); });
                    field(*found, "focusDistance", [&](const auto& v) { lens.focusDistance = positive(v); });
                    field(*found, "sensorWidth", [&](const auto& v) { lens.sensorWidth = positive(v); });
                    field(*found, "blades", [&](const auto& v)
                    {
                        const auto* const blades = v.if_int64();
                        if (!blades || *blades < 0 || *blades == 1 || *blades == 2
                            || *blades > std::numeric_limits<UInt_32>::max())
                        {
                            fail("expected 0 (a round opening) or a whole number of at least 3 blades");
                            return;
                        }
                        lens.blades = static_cast<UInt_32>(*blades);
                    });
                }
                return lens;
            }

            [[nodiscard]] CameraModel camera(const json::value& value)
            {
                CameraModel camera;
                if (const auto* found = object(value))
                {
                    keys(*found, {"position", "lookAt", "fieldOfView", "sensor", "palette", "automaticGain",
                                  "temperatureRange", "device", "lens"});
                    field(*found, "position", [&](const auto& v) { camera.position = vector3(v, false); });
                    field(*found, "lookAt", [&](const auto& v) { camera.lookAt = vector3(v, false); });
                    field(*found, "fieldOfView", [&](const auto& v)
                    {
                        camera.fieldOfView = number(v);
                        if (!(camera.fieldOfView > Zero<Float>() && camera.fieldOfView < static_cast<Float>(180)))
                        {
                            fail("expected an angle above 0 and below 180 degrees");
                        }
                    });
                    field(*found, "sensor", [&](const auto& v) { camera.sensor = enumeration(v, SensorNames); });
                    field(*found, "palette", [&](const auto& v) { camera.palette = enumeration(v, Palettes); });
                    field(*found, "automaticGain", [&](const auto& v) { camera.automaticGain = boolean(v); });
                    field(*found, "temperatureRange", [&](const auto& v)
                    {
                        const auto range = vector2(v, false);
                        if (!(x(range) > AbsoluteZero && y(range) > x(range)))
                        {
                            fail("expected two temperatures in degrees Celsius, the higher one second");
                        }
                        camera.temperatureRange = range;
                    });
                    field(*found, "device", [&](const auto& v) { camera.device = device(v, camera.sensor); });
                    field(*found, "lens", [&](const auto& v) { camera.lens = lens(v); });
                }
                return camera;
            }

            [[nodiscard]] AmbientLightModel ambient(const json::value& value)
            {
                AmbientLightModel ambient;
                if (const auto* found = object(value))
                {
                    keys(*found, {"color", "brightness", "backgroundShare"});
                    if (found->contains("backgroundShare") && found->size() > 1)
                    {
                        fail("expected a 'backgroundShare' or a 'color' and a 'brightness'");
                        return ambient;
                    }
                    field(*found, "color", [&](const auto& v) { ambient.color = color(v); });
                    field(*found, "brightness", [&](const auto& v) { ambient.brightness = nonNegative(v); });
                    field(*found, "backgroundShare", [&](const auto& v) { ambient.backgroundShare = nonNegative(v); });
                }
                return ambient;
            }

            [[nodiscard]] FogModel fog(const json::value& value)
            {
                FogModel fog;
                const auto* found = object(value);
                if (!found)
                {
                    return fog;
                }
                keys(*found, {"name", "distance", "color", "dropletSize", "anisotropy", "shape", "position", "rotation",
                              "size", "softness", "form", "scale", "falloffHeight", "baseHeight", "wisps", "wispSize",
                              "wispSeed"});
                field(*found, "dropletSize", [&](const auto& v) { fog.dropletSize = positive(v); });
                field(*found, "name", [&](const auto& v) { fog.name = string(v); });
                field(*found, "distance", [&](const auto& v) { fog.distance = positive(v); });
                field(*found, "color", [&](const auto& v) { fog.color = color(v); });
                field(*found, "anisotropy", [&](const auto& v)
                {
                    fog.anisotropy = number(v);
                    if (!(fog.anisotropy > NegativeOne<Float>() && fog.anisotropy < One<Float>()))
                    {
                        fail("expected a number above -1 and below 1");
                    }
                });
                field(*found, "shape", [&](const auto& v) { fog.shape = enumeration(v, FogShapes); });
                // what would be read and do nothing
                const auto isForm = fog.shape == raytracer::FogShape::Form;
                const auto isBounded = fog.shape != raytracer::FogShape::Everywhere;
                for (const auto& [name, counts, shapes] : {
                         std::tuple{"position", isBounded, "'box', 'ellipsoid' or 'form'"},
                         std::tuple{"rotation", isBounded, "'box', 'ellipsoid' or 'form'"},
                         std::tuple{"size", isBounded && !isForm, "'box' or 'ellipsoid'"},
                         std::tuple{"softness", isBounded, "'box', 'ellipsoid' or 'form'"},
                         std::tuple{"form", isForm, "'form'"}, std::tuple{"scale", isForm, "'form'"}
                     })
                {
                    if (!counts && found->contains(name))
                    {
                        fail("'" + std::string{name} + "' needs a 'shape': " + shapes);
                        return fog;
                    }
                }
                if (isForm && !found->contains("form"))
                {
                    fail("missing key 'form'");
                    return fog;
                }
                field(*found, "form", [&](const auto& v)
                {
                    fog.form = form(v);
                    if (fog.form.kind == FormKind::Disc || fog.form.kind == FormKind::Tree)
                    {
                        fail("a disc and a tree can't hold fog: they have no inside");
                    }
                });
                field(*found, "scale", [&](const auto& v)
                {
                    fog.scale = vector3(v, true);
                    if (!allTrue(fog.scale > Zero<Float3>()))
                    {
                        fail("expected a scale above 0");
                    }
                });
                field(*found, "position", [&](const auto& v) { fog.position = vector3(v, false); });
                field(*found, "rotation", [&](const auto& v) { fog.rotation = vector3(v, false); });
                field(*found, "size", [&](const auto& v)
                {
                    fog.size = vector3(v, true);
                    if (!allTrue(fog.size > Zero<Float3>()))
                    {
                        fail("expected sizes above 0");
                    }
                });
                field(*found, "softness", [&](const auto& v)
                {
                    fog.softness = within(v, Zero<Float>(), One<Float>());
                });
                field(*found, "falloffHeight", [&](const auto& v) { fog.falloffHeight = nonNegative(v); });
                field(*found, "baseHeight", [&](const auto& v) { fog.baseHeight = number(v); });
                field(*found, "wisps", [&](const auto& v) { fog.wisps = within(v, Zero<Float>(), One<Float>()); });
                field(*found, "wispSize", [&](const auto& v) { fog.wispSize = positive(v); });
                field(*found, "wispSeed", [&](const auto& v) { fog.wispSeed = integer(v, 0, 1 << 30); });
                return fog;
            }

            [[nodiscard]] SceneModel scene(const json::value& value)
            {
                SceneModel scene{};
                const auto* found = object(value);
                if (!found)
                {
                    return scene;
                }
                keys(*found, {"$schema", "name", "description", "camera", "background", "ambient", "fog", "heat",
                              "lights", "objects"});
                field(*found, "name", [&](const auto& v) { scene.name = string(v); });
                field(*found, "description", [&](const auto& v) { scene.description = string(v); });
                field(*found, "camera", [&](const auto& v) { scene.camera = camera(v); });
                field(*found, "background", [&](const auto& v) { scene.background = background(v); });
                field(*found, "ambient", [&](const auto& v) { scene.ambient = ambient(v); });
                field(*found, "fog", [&](const auto& v)
                {
                    if (const auto* fogs = array(v))
                    {
                        elements(*fogs, [&](const auto& f) { scene.fogs.push_back(fog(f)); });
                    }
                });
                field(*found, "heat", [&](const auto& v) { scene.heat = sceneHeat(v); });
                field(*found, "lights", [&](const auto& v)
                {
                    if (const auto* lights = array(v))
                    {
                        elements(*lights, [&](const auto& l) { scene.lights.push_back(light(l)); });
                    }
                });
                field(*found, "objects", [&](const auto& v)
                {
                    if (const auto* objects = array(v))
                    {
                        elements(*objects, [&](const auto& o) { scene.objects.push_back(sceneObject(o)); });
                    }
                });
                return scene;
            }
        };

        // ---- writing

        // The float as the double of its shortest decimal: printed shortest again, it reads back as the same float
        [[nodiscard]] json::value number(const Float value)
        {
            if (!std::isfinite(value))
            {
                return Zero<double>();
            }
            std::array<char, 64> buffer{};
            const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
            auto result = Zero<double>();
            std::from_chars(buffer.data(), end, result);
            return result;
        }

        template <ASizeT Count>
        [[nodiscard]] json::value numbers(const std::array<Float, Count>& values)
        {
            json::array array;
            for (const auto value : values)
            {
                array.push_back(number(value));
            }
            return array;
        }

        template <ASizeT Count>
        [[nodiscard]] bool allEqual(const std::array<Float, Count>& values) noexcept
        {
            return std::ranges::all_of(values, [&values](const Float value) { return value == values.front(); });
        }

        // Uniform values as one number, others as an array
        template <ASizeT Count>
        [[nodiscard]] json::value broadcastNumbers(const std::array<Float, Count>& values)
        {
            return allEqual(values) ? number(values.front()) : numbers(values);
        }

        // The components of the model's vectors as the numbers above take them
        [[nodiscard]] std::array<Float, 2> components(const Float2& values) noexcept
        {
            alignas(XMM_ALIGNMENT) std::array<Float, 2> result{};
            store(values, result.data());
            return result;
        }

        [[nodiscard]] json::value numbers(const Float2& values)
        {
            return numbers(components(values));
        }

        [[nodiscard]] json::value broadcastNumbers(const Float2& values)
        {
            return broadcastNumbers(components(values));
        }

        [[nodiscard]] std::array<Float, 3> components(const Float3& values) noexcept
        {
            std::array<Float, 3> result{};
            store(values, result.data());
            return result;
        }

        [[nodiscard]] json::value numbers(const Float3& values)
        {
            return numbers(components(values));
        }

        [[nodiscard]] bool allEqual(const Float3& values) noexcept
        {
            return allEqual(components(values));
        }

        [[nodiscard]] json::value broadcastNumbers(const Float3& values)
        {
            return broadcastNumbers(components(values));
        }

        // #rrggbb where each channel is an 8-bit step
        [[nodiscard]] std::optional<std::string> hex(const Float3& values)
        {
            std::string text = "#";
            for (const auto value : components(values))
            {
                const auto step = std::round(value * static_cast<Float>(255));
                if (step < Zero<Float>() || step > static_cast<Float>(255)
                    || static_cast<Float>(step) / static_cast<Float>(255) != value)
                {
                    return std::nullopt;
                }
                constexpr std::string_view Digits = "0123456789abcdef";
                const auto byte = static_cast<unsigned>(step);
                text += Digits[byte >> 4u];
                text += Digits[byte & 0xfu];
            }
            return text;
        }

        // A parametric spectrum: its bands and edges, the defaults left out (none of either: {})
        [[nodiscard]] json::object shape(const SpectrumShape& shape)
        {
            json::object object;
            if (!shape.bands.empty())
            {
                json::array bands;
                for (const auto& band : shape.bands)
                {
                    json::object written;
                    written["peak"] = number(band.peak);
                    written["width"] = number(band.width);
                    if (band.height != One<Float>())
                    {
                        written["height"] = number(band.height);
                    }
                    bands.push_back(std::move(written));
                }
                object["bands"] = std::move(bands);
            }
            if (!shape.edges.empty())
            {
                json::array edges;
                for (const auto& edge : shape.edges)
                {
                    json::object written;
                    written["wavelength"] = number(edge.wavelength);
                    written["width"] = number(edge.width);
                    if (edge.below != Zero<Float>())
                    {
                        written["below"] = number(edge.below);
                    }
                    if (edge.above != One<Float>())
                    {
                        written["above"] = number(edge.above);
                    }
                    edges.push_back(std::move(written));
                }
                object["edges"] = std::move(edges);
            }
            return object;
        }

        [[nodiscard]] json::value color(const Color& color)
        {
            json::object object;
            switch (color.space)
            {
            case ColorSpace::SRGB:
                if (const auto encoded = hex(color.values))
                {
                    object["srgb"] = text(*encoded);
                }
                else
                {
                    object["srgb"] = numbers(color.values);
                }
                break;
            case ColorSpace::LinearSRGB: object["linear-srgb"] = numbers(color.values);
                break;
            case ColorSpace::XYZ: object["xyz"] = numbers(color.values);
                break;
            case ColorSpace::XyY: object["xyY"] = numbers(color.values);
                break;
            case ColorSpace::HSV: object["hsv"] = numbers(color.values);
                break;
            case ColorSpace::Blackbody: object["blackbody"] = number(x(color.values));
                break;
            case ColorSpace::D65:
            case ColorSpace::IlluminantA: object["illuminant"] = nameOf(Illuminants, color.space);
                break;
            case ColorSpace::Lamp: object["lamp"] = nameOf(Lamps, color.lamp);
                break;
            case ColorSpace::NarrowBand:
            {
                json::object band;
                band["peak"] = number(x(color.values));
                if (y(color.values) != Zero<Float>())
                {
                    band["width"] = number(y(color.values));
                }
                object["band"] = std::move(band);
                break;
            }
            case ColorSpace::Spectrum:
            case ColorSpace::Emission:
            {
                const auto* key = color.space == ColorSpace::Emission ? "emission" : "spectrum";
                if (!color.spectrum)
                {
                    // (one without a table is black)
                    object["linear-srgb"] = numbers(Zero<Float3>());
                    break;
                }
                if (!color.spectrum->file.empty())
                {
                    object[key] = text(color.spectrum->file);
                    break;
                }
                if (color.spectrum->shape)
                {
                    object[key] = shape(*color.spectrum->shape);
                    break;
                }
                {
                    json::object table;
                    table["start"] = number(color.spectrum->first);
                    if (color.spectrum->values.size() > 1)
                    {
                        table["step"] = number(color.spectrum->step);
                    }
                    json::array values;
                    for (const auto value : color.spectrum->values)
                    {
                        values.push_back(number(value));
                    }
                    table["values"] = std::move(values);
                    object[key] = std::move(table);
                }
                break;
            }
            }
            return object;
        }

        [[nodiscard]] json::value channel(const ChannelModel& channel);

        // Two limits of a height, null where there is none
        [[nodiscard]] json::value heightLimits(const std::optional<Float>& lowest, const std::optional<Float>& highest)
        {
            const auto limit = [](const std::optional<Float>& height)
            {
                return height ? json::value(number(*height)) : json::value(nullptr);
            };
            return json::array{limit(lowest), limit(highest)};
        }

        // A layer of a channel, with its place unless it is the lowest one
        [[nodiscard]] json::value layer(const ChannelModel& layer, const bool lowest)
        {
            json::object object;
            object["channel"] = channel(layer);
            if (lowest)
            {
                return object;
            }
            const auto& place = layer.place;
            const auto defaults = LayerPlaceModel{};
            if (place.lowest || place.highest)
            {
                object["height"] = heightLimits(place.lowest, place.highest);
            }
            if (place.heightBlend != defaults.heightBlend)
            {
                object["heightBlend"] = number(place.heightBlend);
            }
            if (place.flattest != defaults.flattest || place.steepest != defaults.steepest)
            {
                object["slope"] = json::array{number(place.flattest), number(place.steepest)};
            }
            if (place.slopeBlend != defaults.slopeBlend)
            {
                object["slopeBlend"] = number(place.slopeBlend);
            }
            if (place.cover != defaults.cover)
            {
                object["cover"] = number(place.cover);
            }
            if (place.patchSize != defaults.patchSize)
            {
                object["patchSize"] = number(place.patchSize);
            }
            if (place.patchSoftness != defaults.patchSoftness)
            {
                object["patchSoftness"] = number(place.patchSoftness);
            }
            if (place.seed != defaults.seed)
            {
                object["seed"] = place.seed;
            }
            return object;
        }

        // A solid noise: its size and seed always, one number where the size is the same along every axis
        [[nodiscard]] json::value solidNoise(const SolidNoiseModel& noise)
        {
            const auto defaults = SolidNoiseModel{};
            json::object object;
            object["size"] = broadcastNumbers(noise.size);
            if (noise.shape != defaults.shape)
            {
                object["shape"] = nameOf(NoiseShapes, noise.shape);
            }
            if (noise.octaves != defaults.octaves)
            {
                object["octaves"] = noise.octaves;
            }
            if (noise.detail != defaults.detail)
            {
                object["detail"] = number(noise.detail);
            }
            object["seed"] = noise.seed;
            if (noise.tubeRadius)
            {
                object["tubeRadius"] = number(*noise.tubeRadius);
            }
            return object;
        }

        [[nodiscard]] json::value waves(const WavesModel& waves)
        {
            const auto defaults = WavesModel{};
            json::object object;
            object["wind"] = number(waves.wind);
            if (waves.direction != defaults.direction)
            {
                object["direction"] = number(waves.direction);
            }
            if (waves.fetch)
            {
                object["fetch"] = number(*waves.fetch);
            }
            if (waves.time != defaults.time)
            {
                object["time"] = number(waves.time);
            }
            if (waves.seed != defaults.seed)
            {
                object["seed"] = waves.seed;
            }
            return object;
        }

        [[nodiscard]] json::value channel(const ChannelModel& channel)
        {
            switch (channel.kind)
            {
            case ChannelKind::Constant:
                if (channel.color.space == ColorSpace::LinearSRGB && allEqual(channel.color.values))
                {
                    return number(x(channel.color.values));
                }
                return color(channel.color);
            case ChannelKind::Texture:
                {
                    json::object object;
                    object["texture"] = text(channel.texture);
                    if (channel.linear)
                    {
                        object["linear"] = true;
                    }
                    if (channel.wrap != raytracer::TextureWrap::Repeat)
                    {
                        object["wrap"] = nameOf(TextureWraps, channel.wrap);
                    }
                    if (channel.imageChannel != raytracer::ImageChannel::All)
                    {
                        object["channel"] = nameOf(ImageChannels, channel.imageChannel);
                    }
                    return object;
                }
            case ChannelKind::Noise:
                {
                    json::object object;
                    object["noise"] = nameOf(NoiseKinds, channel.noise);
                    object["octaves"] = channel.octaves;
                    if (channel.seed != ChannelModel{}.seed)
                    {
                        object["seed"] = channel.seed;
                    }
                    return object;
                }
            case ChannelKind::SolidNoise:
                {
                    json::object object;
                    object["solidNoise"] = solidNoise(channel.solidNoise);
                    return object;
                }
            case ChannelKind::Waves: return json::object{{"waves", waves(channel.waves)}};
            case ChannelKind::Normals: return "normals";
            case ChannelKind::Product:
                {
                    json::array factors;
                    for (const auto& factor : channel.factors)
                    {
                        factors.push_back(scenemodel::channel(factor));
                    }
                    json::object object;
                    object["product"] = std::move(factors);
                    return object;
                }
            case ChannelKind::Layers:
                {
                    json::array layers;
                    for (const auto& each : channel.layers)
                    {
                        layers.push_back(layer(each, layers.empty()));
                    }
                    json::object object;
                    object["layers"] = std::move(layers);
                    return object;
                }
            }
            return Zero<double>();
        }

        [[nodiscard]] json::value beyondVisible(const BeyondVisibleModel& beyond)
        {
            // a spectrum is written as a colour's: {"spectrum": ...}
            if (beyond.spectrum)
            {
                return color(Color::ofSpectrum(beyond.spectrum));
            }
            json::object object;
            if (beyond.nearInfrared)
            {
                object["nearInfrared"] = number(*beyond.nearInfrared);
            }
            if (beyond.ultraviolet)
            {
                object["ultraviolet"] = number(*beyond.ultraviolet);
            }
            return object;
        }

        // A number, or with an inside or a pattern an object
        [[nodiscard]] json::value temperature(const TemperatureModel& model)
        {
            if (model.celsius && !model.conductance && !model.pattern)
            {
                return number(*model.celsius);
            }
            json::object object;
            if (model.celsius)
            {
                object["value"] = number(*model.celsius);
                if (model.conductance)
                {
                    object["conductance"] = number(*model.conductance);
                }
            }
            if (model.pattern)
            {
                object["pattern"] = channel(*model.pattern);
                if (model.span != TemperatureModel{}.span)
                {
                    object["span"] = number(model.span);
                }
            }
            return object;
        }

        [[nodiscard]] json::value material(const MaterialModel& material)
        {
            json::object object;
            object["type"] = nameOf(MaterialTypes, material.type);
            // a clear dielectric has no colour
            if (material.type != MaterialType::Dielectric || material.cloudiness != Zero<Float>())
            {
                object["color"] = color(material.color);
            }
            if (material.type == MaterialType::Metal && material.metal)
            {
                object["metal"] = nameOf(Metals, *material.metal);
            }
            if (material.type == MaterialType::Plastic || material.type == MaterialType::Subsurface)
            {
                object["specular"] = number(material.specular);
            }
            if (material.glossy())
            {
                object["sheen"] = number(material.sheen);
            }
            if (material.type == MaterialType::Plastic || material.type == MaterialType::Metal
                || material.type == MaterialType::Dielectric || material.type == MaterialType::Subsurface
                || material.glossy())
            {
                object["roughness"] = number(material.roughness);
            }
            if (material.type == MaterialType::Plastic && material.metalness != Zero<Float>())
            {
                object["metalness"] = number(material.metalness);
            }
            // a glass's own index goes without saying
            const auto glass = material.type == MaterialType::Dielectric && material.glass;
            if ((material.type == MaterialType::Dielectric || material.ior != One<Float>())
                && !(glass && material.ior == raytracer::spectral::Dispersion::indexOf(*material.glass)))
            {
                object["ior"] = number(material.ior);
            }
            if (glass)
            {
                object["glass"] = nameOf(Glasses, *material.glass);
            }
            if (material.type == MaterialType::Dielectric && material.abbeNumber > Zero<Float>())
            {
                object["abbeNumber"] = number(material.abbeNumber);
            }
            if (material.filmed())
            {
                json::object film;
                film["ior"] = number(material.filmIor);
                film["thickness"] = number(material.filmThickness);
                object["film"] = std::move(film);
            }
            // clear glass (the default) has no absorption
            if (material.type == MaterialType::Dielectric
                && (material.absorptionColor != Color{} || material.absorptionDistance != One<Float>()))
            {
                json::object absorption;
                absorption["color"] = color(material.absorptionColor);
                absorption["distance"] = number(material.absorptionDistance);
                object["absorption"] = std::move(absorption);
            }
            if (material.type == MaterialType::Dielectric && material.cloudiness != Zero<Float>())
            {
                object["cloudiness"] = number(material.cloudiness);
            }
            if (material.scatters())
            {
                json::object scattering;
                scattering["color"] = color(material.scatteringTint);
                scattering["distance"] = number(material.scatteringDistance);
                object["scattering"] = std::move(scattering);
            }
            // how it scatters: the type's scattering lengths, or an override's
            if (material.scatters() || material.channelOverride(MaterialChannel::Subsurface))
            {
                if (material.subsurfaceMethod != ScatteringMethod::Profile)
                {
                    object["method"] = nameOf(ScatteringMethods, material.subsurfaceMethod);
                }
                if (material.anisotropy != Zero<Float>())
                {
                    object["anisotropy"] = number(material.anisotropy);
                }
            }
            // (a transmitted colour takes the translucency's place)
            if (material.twoSided())
            {
                object["transmitted"] = color(*material.transmitted);
            }
            else if (material.type == MaterialType::Translucent)
            {
                object["translucency"] = number(material.translucency);
            }
            if (material.type == MaterialType::Emissive && material.brightness != One<Float>())
            {
                object["brightness"] = number(material.brightness);
            }
            if (material.beyondVisibleChannel())
            {
                object["beyondVisible"] = beyondVisible(material.beyondVisible);
            }
            if (material.heat != MaterialHeatModel{})
            {
                json::object heat;
                if (material.heat.substance)
                {
                    heat["substance"] = nameOf(Substances, *material.heat.substance);
                }
                if (material.heat.thickness)
                {
                    heat["thickness"] = number(*material.heat.thickness);
                }
                if (material.heat.emissivity)
                {
                    heat["emissivity"] = number(*material.heat.emissivity);
                }
                if (material.heat.refractionIndex)
                {
                    heat["refractionIndex"] = number(*material.heat.refractionIndex);
                }
                if (material.heat.efficacy)
                {
                    heat["efficacy"] = number(*material.heat.efficacy);
                }
                if (material.heat.temperature)
                {
                    heat["temperature"] = temperature(*material.heat.temperature);
                }
                object["heat"] = std::move(heat);
            }
            if (material.bumpHeight != Zero<Float>())
            {
                object["bumpHeight"] = number(material.bumpHeight);
            }
            json::object channels;
            for (const auto& [kind, name] : MaterialChannels)
            {
                if (const auto& overridden = material.channelOverride(kind))
                {
                    channels[name] = channel(*overridden);
                }
            }
            if (!channels.empty())
            {
                object["channels"] = std::move(channels);
            }
            return object;
        }

        [[nodiscard]] json::value placement(const PlacementModel& placement);

        [[nodiscard]] json::value form(const FormModel& form);

        // A CSG form's operand: its form, placement and material, a CSG layer's its grid
        [[nodiscard]] json::value operand(const FormOperandModel& operand)
        {
            json::object object;
            object["form"] = form(operand.form);
            if (auto placed = placement(operand.placement); !placed.as_object().empty())
            {
                object["placement"] = std::move(placed);
            }
            if (operand.material)
            {
                object["material"] = material(*operand.material);
            }
            if (operand.count != FormOperandModel().count)
            {
                object["count"] = json::array{operand.count[0], operand.count[1], operand.count[2]};
            }
            if (anyTrue(operand.spacing != Zero<Float3>()))
            {
                object["spacing"] = numbers(operand.spacing);
            }
            return object;
        }

        [[nodiscard]] json::value operands(const std::vector<FormOperandModel>& operands)
        {
            json::array array;
            for (const auto& each : operands)
            {
                array.push_back(operand(each));
            }
            return array;
        }

        [[nodiscard]] json::value points(const std::vector<Float2>& points)
        {
            json::array array;
            for (const auto& point : points)
            {
                array.push_back(numbers(point));
            }
            return array;
        }

        [[nodiscard]] json::value objectNames(const std::vector<std::string>& objects)
        {
            json::array names;
            for (const auto& name : objects)
            {
                names.push_back(text(name));
            }
            return names;
        }

        // What is cut out of a landscape: a solid, or the box around objects
        [[nodiscard]] json::value landscapeCut(const LandscapeCutModel& cut)
        {
            if (cut.shape == CutShape::Solid)
            {
                return operand(cut.solid);
            }
            json::object object;
            object["objects"] = objectNames(cut.objects);
            if (cut.margin != LandscapeCutModel{}.margin)
            {
                object["margin"] = number(cut.margin);
            }
            if (cut.solid.material)
            {
                object["material"] = material(*cut.solid.material);
            }
            return object;
        }

        [[nodiscard]] json::value clearing(const ClearingModel& clearing)
        {
            const ClearingModel defaults;
            json::object object;
            object["shape"] = nameOf(ClearingShapes, clearing.shape);
            const auto numberField = [&](const std::string_view key, const Float ClearingModel::* member)
            {
                if (clearing.*member != defaults.*member)
                {
                    object[key] = number(clearing.*member);
                }
            };
            const auto placed = clearing.shape == ClearingShape::Rectangle || clearing.shape == ClearingShape::Disc;
            if (placed && anyTrue(clearing.position != defaults.position))
            {
                object["position"] = numbers(clearing.position);
            }
            switch (clearing.shape)
            {
            case ClearingShape::Rectangle:
                if (anyTrue(clearing.size != defaults.size))
                {
                    object["size"] = broadcastNumbers(clearing.size);
                }
                numberField("rotation", &ClearingModel::rotation);
                break;
            case ClearingShape::Disc:
                numberField("radius", &ClearingModel::radius);
                break;
            case ClearingShape::Outline:
                object["points"] = points(clearing.points);
                break;
            case ClearingShape::Objects:
                object["objects"] = objectNames(clearing.objects);
                break;
            }
            numberField("margin", &ClearingModel::margin);
            numberField("blend", &ClearingModel::blend);
            if (clearing.height)
            {
                object["height"] = number(*clearing.height);
            }
            return object;
        }

        // The landscape's parameters into its form's object: the seed always, the others where they aren't the defaults
        void landscapeParameters(const LandscapeModel& landscape, json::object& object)
        {
            const LandscapeModel defaults;
            const auto numberField = [&](const std::string_view key, const Float LandscapeModel::* member)
            {
                if (landscape.*member != defaults.*member)
                {
                    object[key] = number(landscape.*member);
                }
            };
            object["seed"] = landscape.seed;
            if (anyTrue(landscape.size != defaults.size))
            {
                object["size"] = broadcastNumbers(landscape.size);
            }
            numberField("height", &LandscapeModel::height);
            numberField("featureSize", &LandscapeModel::featureSize);
            numberField("roughness", &LandscapeModel::roughness);
            numberField("ridges", &LandscapeModel::ridges);
            numberField("warp", &LandscapeModel::warp);
            numberField("edge", &LandscapeModel::edge);
            numberField("erosion", &LandscapeModel::erosion);
            numberField("steepest", &LandscapeModel::steepest);
            numberField("depth", &LandscapeModel::depth);
            if (landscape.resolution != defaults.resolution)
            {
                object["resolution"] = landscape.resolution;
            }
            if (!landscape.clearings.empty())
            {
                json::array clearings;
                for (const auto& each : landscape.clearings)
                {
                    clearings.push_back(clearing(each));
                }
                object["clearings"] = std::move(clearings);
            }
            if (!landscape.cuts.empty())
            {
                json::array cuts;
                for (const auto& each : landscape.cuts)
                {
                    cuts.push_back(landscapeCut(each));
                }
                object["cuts"] = std::move(cuts);
            }
        }

        // Writes a struct's members where they aren't its defaults
        template <typename Model>
        class ChangedMembers
        {
        public:
            ChangedMembers(const Model& model, json::object& object) : model(&model), object(&object)
            {
            }

            void operator()(const std::string_view key, const Float Model::* member) const
            {
                if (model->*member != defaults.*member)
                {
                    (*object)[key] = number(model->*member);
                }
            }

            void operator()(const std::string_view key, const int Model::* member) const
            {
                if (model->*member != defaults.*member)
                {
                    (*object)[key] = model->*member;
                }
            }

            template <typename Value, ASizeT Count>
            void operator()(
                const std::string_view key, const Value Model::* member, const std::array<Named<Value>, Count>& names
            ) const
            {
                if (model->*member != defaults.*member)
                {
                    (*object)[key] = nameOf(names, model->*member);
                }
            }

        private:
            const Model* model;
            json::object* object;
            Model defaults{};
        };

        [[nodiscard]] json::value treeBranches(const TreeBranchesModel& branches)
        {
            json::object object;
            const ChangedMembers<TreeBranchesModel> write(branches, object);
            object["count"] = branches.count;
            write("perWhorl", &TreeBranchesModel::perWhorl);
            write("arrangement", &TreeBranchesModel::arrangement, BranchArrangements);
            write("bare", &TreeBranchesModel::bare);
            write("length", &TreeBranchesModel::length);
            write("lengthVariation", &TreeBranchesModel::lengthVariation);
            write("angle", &TreeBranchesModel::angle);
            write("tipAngle", &TreeBranchesModel::tipAngle);
            write("angleVariation", &TreeBranchesModel::angleVariation);
            write("turn", &TreeBranchesModel::turn);
            write("bend", &TreeBranchesModel::bend);
            write("wobble", &TreeBranchesModel::wobble);
            return object;
        }

        [[nodiscard]] json::value treeLeaves(const TreeLeavesModel& leaves)
        {
            json::object object;
            const ChangedMembers<TreeLeavesModel> write(leaves, object);
            write("shape", &TreeLeavesModel::shape, LeafShapes);
            write("count", &TreeLeavesModel::count);
            write("share", &TreeLeavesModel::share);
            write("arrangement", &TreeLeavesModel::arrangement, BranchArrangements);
            write("bare", &TreeLeavesModel::bare);
            write("size", &TreeLeavesModel::size);
            write("sizeVariation", &TreeLeavesModel::sizeVariation);
            write("width", &TreeLeavesModel::width);
            write("angle", &TreeLeavesModel::angle);
            write("angleVariation", &TreeLeavesModel::angleVariation);
            write("bend", &TreeLeavesModel::bend);
            write("facing", &TreeLeavesModel::facing);
            return object;
        }

        [[nodiscard]] json::value storm(const StormModel& storm)
        {
            json::object object;
            const ChangedMembers<StormModel> write(storm, object);
            write("speed", &StormModel::speed);
            write("direction", &StormModel::direction);
            write("yearsAgo", &StormModel::yearsAgo);
            return object;
        }

        [[nodiscard]] json::value treeCondition(const TreeConditionModel& condition)
        {
            json::object object;
            const ChangedMembers<TreeConditionModel> write(condition, object);
            write("shade", &TreeConditionModel::shade);
            write("drought", &TreeConditionModel::drought);
            write("yearsDead", &TreeConditionModel::yearsDead);
            write("yearsToRot", &TreeConditionModel::yearsToRot);
            write("mossYears", &TreeConditionModel::mossYears);
            write("fungi", &TreeConditionModel::fungi);
            if (condition.storm != StormModel{})
            {
                object["storm"] = storm(condition.storm);
            }
            write("anchorage", &TreeConditionModel::anchorage);
            write("strength", &TreeConditionModel::strength);
            return object;
        }

        // The tree's parameters into its form's object: the seed always, the others where they aren't the defaults
        void treeParameters(const TreeModel& tree, json::object& object)
        {
            const TreeModel defaults;
            const ChangedMembers<TreeModel> write(tree, object);
            object["seed"] = tree.seed;
            write("height", &TreeModel::height);
            write("trunkRadius", &TreeModel::trunkRadius);
            write("flare", &TreeModel::flare);
            write("stems", &TreeModel::stems);
            write("stemVariation", &TreeModel::stemVariation);
            write("lean", &TreeModel::lean);
            write("leanVariation", &TreeModel::leanVariation);
            write("forks", &TreeModel::forks);
            write("forkAngle", &TreeModel::forkAngle);
            write("bend", &TreeModel::bend);
            write("wobble", &TreeModel::wobble);
            write("crown", &TreeModel::crown, CrownShapes);
            write("thinning", &TreeModel::thinning);
            if (tree.branches != defaults.branches)
            {
                json::array levels;
                for (const auto& level : tree.branches)
                {
                    levels.push_back(treeBranches(level));
                }
                object["branches"] = std::move(levels);
            }
            if (tree.leaves != defaults.leaves)
            {
                object["leaves"] = treeLeaves(tree.leaves);
            }
            write("detail", &TreeModel::detail);
            if (tree.condition != defaults.condition)
            {
                object["condition"] = treeCondition(tree.condition);
            }
        }

        json::value form(const FormModel& form)
        {
            if (form.kind == FormKind::Mesh)
            {
                json::object object;
                object["type"] = "mesh";
                object["name"] = text(form.mesh);
                if (form.fit > Zero<Float>())
                {
                    object["fit"] = number(form.fit);
                }
                return object;
            }
            const auto defaults = FormModel::of(form.kind);
            json::object object;
            object["type"] = nameOf(FormKinds, form.kind);
            const auto numberField = [&](const std::string_view key, const Float FormModel::* member)
            {
                if (form.*member != defaults.*member)
                {
                    object[key] = number(form.*member);
                }
            };
            switch (form.kind)
            {
            case FormKind::Box:
                if (form.boxMapping != defaults.boxMapping)
                {
                    object["mapping"] = nameOf(BoxMappings, form.boxMapping);
                }
                break;
            case FormKind::Cone:
            case FormKind::RoundCone:
                numberField("bottomRadius", &FormModel::bottomRadius);
                numberField("topRadius", &FormModel::topRadius);
                break;
            case FormKind::Capsule:
                numberField("radius", &FormModel::radius);
                break;
            case FormKind::RoundBox:
                if (anyTrue(form.size != defaults.size))
                {
                    object["size"] = numbers(form.size);
                }
                numberField("rounding", &FormModel::rounding);
                break;
            case FormKind::RoundedCylinder:
                numberField("radius", &FormModel::radius);
                numberField("rounding", &FormModel::rounding);
                break;
            case FormKind::Torus:
                numberField("tubeRadius", &FormModel::tubeRadius);
                break;
            case FormKind::CappedTorus:
                numberField("tubeRadius", &FormModel::tubeRadius);
                numberField("angle", &FormModel::angle);
                break;
            case FormKind::Link:
                numberField("width", &FormModel::width);
                numberField("tubeRadius", &FormModel::tubeRadius);
                break;
            case FormKind::Pyramid:
                if (anyTrue(form.bottomSize != defaults.bottomSize))
                {
                    object["bottomSize"] = numbers(form.bottomSize);
                }
                if (anyTrue(form.topSize != defaults.topSize))
                {
                    object["topSize"] = numbers(form.topSize);
                }
                break;
            case FormKind::Goursat:
                numberField("hollowness", &FormModel::hollowness);
                break;
            case FormKind::TubePath:
                if (!samePath(form.path, defaults.path))
                {
                    json::array points;
                    for (const auto& point : form.path)
                    {
                        points.push_back(numbers(point));
                    }
                    object["points"] = std::move(points);
                }
                numberField("tubeRadius", &FormModel::tubeRadius);
                break;
            case FormKind::Landscape:
                landscapeParameters(form.landscape, object);
                break;
            case FormKind::Tree:
                treeParameters(form.tree, object);
                break;
            case FormKind::Lathe:
                if (!sameProfile(form.profile, defaults.profile))
                {
                    object["profile"] = points(form.profile);
                }
                numberField("smoothing", &FormModel::smoothing);
                break;
            case FormKind::CSG:
                if (form.operation != defaults.operation)
                {
                    object["operation"] = nameOf(CSGOperations, form.operation);
                }
                if (form.operands != defaults.operands)
                {
                    object["operands"] = operands(form.operands);
                }
                break;
            case FormKind::CSGLayer:
                if (form.operands != defaults.operands)
                {
                    object["positives"] = operands(form.operands);
                }
                if (form.cutouts != defaults.cutouts)
                {
                    object["cutouts"] = operands(form.cutouts);
                }
                break;
            default:
                break;
            }
            if (object.size() > One<ASizeT>())
            {
                return object;
            }
            return nameOf(FormKinds, form.kind);
        }

        [[nodiscard]] json::value placement(const PlacementModel& placement)
        {
            const PlacementModel defaults;
            json::object object;
            if (anyTrue(placement.scale != defaults.scale))
            {
                object["scale"] = broadcastNumbers(placement.scale);
            }
            if (anyTrue(placement.rotation != defaults.rotation))
            {
                object["rotation"] = numbers(placement.rotation);
            }
            if (anyTrue(placement.translation != defaults.translation))
            {
                object["translation"] = numbers(placement.translation);
            }
            if (placement.anchor != defaults.anchor)
            {
                object["anchor"] = nameOf(Anchors, placement.anchor);
            }
            return object;
        }

        [[nodiscard]] json::value textureTransform(const TextureTransformModel& transform)
        {
            const TextureTransformModel defaults;
            json::object object;
            if (anyTrue(transform.scale != defaults.scale))
            {
                object["scale"] = broadcastNumbers(transform.scale);
            }
            if (transform.rotation != defaults.rotation)
            {
                object["rotation"] = number(transform.rotation);
            }
            if (anyTrue(transform.translation != defaults.translation))
            {
                object["translation"] = numbers(transform.translation);
            }
            return object;
        }

        [[nodiscard]] json::value meshMaterials(const std::vector<MeshMaterialModel>& materials)
        {
            json::object named;
            for (const auto& [name, replacement] : materials)
            {
                named[name] = material(replacement);
            }
            return named;
        }

        // A kind of plant: its form, material, seed and density always
        [[nodiscard]] json::value plants(const PlantsModel& plants)
        {
            json::object object;
            const PlantsModel defaults;
            const ChangedMembers<PlantsModel> write(plants, object);
            if (!plants.name.empty())
            {
                object["name"] = text(plants.name);
            }
            object["form"] = form(plants.plant.form);
            object["material"] = material(plants.plant.material);
            if (!plants.plant.meshMaterials.empty())
            {
                object["materials"] = meshMaterials(plants.plant.meshMaterials);
            }
            object["seed"] = plants.seed;
            if (plants.plant.form.kind == FormKind::Tree)
            {
                write("variants", &PlantsModel::variants);
            }
            if (plants.plant.form.kind == FormKind::Tree)
            {
                write("dead", &PlantsModel::dead);
            }
            object["density"] = number(plants.density);
            write("spacing", &PlantsModel::spacing);
            if (plants.leastSize != defaults.leastSize || plants.mostSize != defaults.mostSize)
            {
                object["size"] = broadcastNumbers(Float2(plants.leastSize, plants.mostSize));
            }
            if (plants.lowest || plants.highest)
            {
                object["height"] = heightLimits(plants.lowest, plants.highest);
            }
            if (plants.flattest != defaults.flattest || plants.steepest != defaults.steepest)
            {
                object["slope"] = json::array{number(plants.flattest), number(plants.steepest)};
            }
            return object;
        }

        [[nodiscard]] json::value sceneObject(const ObjectModel& model)
        {
            json::object object;
            if (!model.name.empty())
            {
                object["name"] = text(model.name);
            }
            if (!model.description.empty())
            {
                object["description"] = text(model.description);
            }
            object["form"] = form(model.form);
            if (auto placed = placement(model.placement); !placed.as_object().empty())
            {
                object["placement"] = std::move(placed);
            }
            object["material"] = material(model.material);
            if (!model.meshMaterials.empty())
            {
                object["materials"] = meshMaterials(model.meshMaterials);
            }
            if (auto transform = textureTransform(model.textureTransform); !transform.as_object().empty())
            {
                object["textureTransform"] = std::move(transform);
            }
            if (model.temperature.pattern || model.temperature.celsius)
            {
                object["temperature"] = temperature(model.temperature);
            }
            if (!model.plants.empty() && model.form.kind == FormKind::Landscape)
            {
                json::array kinds;
                for (const auto& each : model.plants)
                {
                    kinds.push_back(plants(each));
                }
                object["plants"] = std::move(kinds);
            }
            if (model.storm != StormModel{} && model.form.kind == FormKind::Landscape)
            {
                object["storm"] = storm(model.storm);
            }
            return object;
        }

        [[nodiscard]] json::value faces(const UInt_32 mask)
        {
            if ((mask & LightModel::AllFaces) == LightModel::AllFaces)
            {
                return "all";
            }
            json::array array;
            for (auto bit = Zero<ASizeT>(); bit < FaceNames.size(); ++bit)
            {
                if ((mask & (1u << bit)) != 0u)
                {
                    array.push_back(text(FaceNames[bit]));
                }
            }
            return array;
        }

        [[nodiscard]] json::value photometricOpening(const PhotometricOpeningModel& opening)
        {
            json::object object;
            object["shape"] = nameOf(OpeningShapes, opening.kind);
            if (opening.kind == PhotometricOpeningKind::Profile)
            {
                if (opening.scale != One<Float>())
                {
                    object["scale"] = number(opening.scale);
                }
            }
            else
            {
                object["size"] = numbers(opening.size);
                const auto ellipsoid = opening.kind == PhotometricOpeningKind::Ellipsoid;
                if (opening.height != (ellipsoid ? x(PhotometricOpeningModel{}.size) : Zero<Float>()))
                {
                    object["height"] = number(opening.height);
                }
            }
            if (opening.glow != Zero<Float>())
            {
                object["glow"] = number(opening.glow);
            }
            return object;
        }

        [[nodiscard]] json::value spotOutline(const SpotOutlineModel& outline)
        {
            json::object object;
            object["shape"] = nameOf(SpotShapes, outline.shape);
            if (outline.shape == SpotOutlineShape::Disc)
            {
                object["radius"] = number(outline.radius);
            }
            else
            {
                object["size"] = numbers(outline.size);
            }
            return object;
        }

        [[nodiscard]] json::value spotFilter(const SpotModel& spot)
        {
            if (spot.cutoffAngle == SpotModel{}.cutoffAngle)
            {
                return nameOf(SpotFilters, spot.filter);
            }
            json::object object;
            object["type"] = nameOf(SpotFilters, spot.filter);
            object["cutoffAngle"] = number(spot.cutoffAngle);
            return object;
        }

        [[nodiscard]] json::value light(const LightModel& light)
        {
            json::object object;
            if (!light.name.empty())
            {
                object["name"] = text(light.name);
            }
            if (!light.description.empty())
            {
                object["description"] = text(light.description);
            }
            object["type"] = nameOf(LightTypes, light.type);
            if (light.type == LightType::Directional)
            {
                object["direction"] = numbers(light.direction);
                if (light.angularRadius != Zero<Float>())
                {
                    object["angularRadius"] = number(light.angularRadius);
                    // (without an angular radius there is no disc: the choice stays with the model alone)
                    if (light.showsDisc)
                    {
                        object["showsDisc"] = true;
                    }
                }
                if (light.anchor)
                {
                    object["anchor"] = numbers(*light.anchor);
                }
            }
            else
            {
                object["position"] = numbers(light.position);
            }
            if (light.type == LightType::Sphere)
            {
                object["radius"] = number(light.radius);
            }
            if (light.type == LightType::Disc || light.type == LightType::Tube)
            {
                if (anyTrue(light.rotation != Zero<Float3>()))
                {
                    object["rotation"] = numbers(light.rotation);
                }
                object["radius"] = number(light.radius);
                if (light.type == LightType::Tube)
                {
                    object["length"] = number(light.length);
                }
                else if (light.twoSided)
                {
                    object["twoSided"] = true;
                }
            }
            if (light.type == LightType::Box)
            {
                object["size"] = numbers(light.size);
                if (anyTrue(light.rotation != Zero<Float3>()))
                {
                    object["rotation"] = numbers(light.rotation);
                }
                if ((light.emittingFaces & LightModel::AllFaces) != LightModel::AllFaces)
                {
                    object["faces"] = faces(light.emittingFaces);
                }
                json::object images;
                for (auto face = Zero<ASizeT>(); face < FaceNames.size(); ++face)
                {
                    if (!light.texture.faces[face].empty())
                    {
                        images[FaceNames[face]] = text(light.texture.faces[face]);
                    }
                }
                if (!images.empty())
                {
                    json::object texture;
                    texture["faces"] = std::move(images);
                    if (light.texture.mode != LightTextureMode::Distribute)
                    {
                        texture["mode"] = nameOf(LightTextureModes, light.texture.mode);
                    }
                    if (light.texture.rotation != Zero<Float>())
                    {
                        texture["rotation"] = number(light.texture.rotation);
                    }
                    object["texture"] = std::move(texture);
                }
            }
            if ((light.type == LightType::Disc || light.type == LightType::Tube || light.type == LightType::Form)
                && !light.texture.image.empty())
            {
                json::object texture;
                texture["image"] = text(light.texture.image);
                if (light.texture.mode != LightTextureMode::Distribute)
                {
                    texture["mode"] = nameOf(LightTextureModes, light.texture.mode);
                }
                if (light.texture.rotation != Zero<Float>())
                {
                    texture["rotation"] = number(light.texture.rotation);
                }
                object["texture"] = std::move(texture);
            }
            if ((light.type == LightType::Box || light.type == LightType::Disc || light.type == LightType::Tube)
                && light.honeycomb > Zero<Float>())
            {
                object["honeycomb"] = number(light.honeycomb);
            }
            if ((light.type == LightType::Box || light.type == LightType::Disc || light.type == LightType::Tube
                 || light.type == LightType::Form)
                && light.falloff > Zero<Float>())
            {
                object["falloff"] = number(light.falloff);
            }
            if (light.type == LightType::Form)
            {
                object["form"] = form(light.form);
                if (anyTrue(light.scale != One<Float3>()))
                {
                    object["scale"] = broadcastNumbers(light.scale);
                }
                if (anyTrue(light.rotation != Zero<Float3>()))
                {
                    object["rotation"] = numbers(light.rotation);
                }
            }
            if (light.type == LightType::Photometric)
            {
                object["target"] = numbers(light.target);
                if (light.roll != Zero<Float>())
                {
                    object["roll"] = number(light.roll);
                }
                object["profile"] = text(light.profile);
                if (light.opening.kind != PhotometricOpeningKind::Point)
                {
                    object["opening"] = photometricOpening(light.opening);
                }
            }
            if (light.type == LightType::Spot)
            {
                object["target"] = numbers(light.target);
                if (light.roll != Zero<Float>())
                {
                    object["roll"] = number(light.roll);
                }
                object["emitter"] = spotOutline(light.spot.emitter);
                object["shutter"] = spotOutline(light.spot.shutter);
                object["length"] = number(light.spot.length);
                if (light.spot.focus)
                {
                    object["focus"] = number(*light.spot.focus);
                }
                if (light.spot.barnDoors)
                {
                    json::object doors;
                    doors["size"] = numbers(light.spot.barnDoors->size);
                    doors["distance"] = number(light.spot.barnDoors->distance);
                    object["barnDoors"] = std::move(doors);
                }
                if (anyTrue(light.spot.tilt != Zero<Float2>()))
                {
                    object["tilt"] = numbers(light.spot.tilt);
                }
                if (light.spot.filter != SpotFilter::Passthrough)
                {
                    object["filter"] = spotFilter(light.spot);
                }
                if (light.spot.gobo)
                {
                    json::object gobo;
                    gobo["texture"] = text(light.spot.gobo->texture);
                    if (light.spot.gobo->plane != GoboPlane::Gate)
                    {
                        gobo["plane"] = nameOf(GoboPlanes, light.spot.gobo->plane);
                    }
                    if (light.spot.gobo->rotation != Zero<Float>())
                    {
                        gobo["rotation"] = number(light.spot.gobo->rotation);
                    }
                    object["gobo"] = std::move(gobo);
                }
                if (light.spot.reflector)
                {
                    object["reflector"] = color(*light.spot.reflector);
                }
                if (light.spot.housing)
                {
                    object["housing"] = true;
                }
            }
            object["color"] = color(light.color);
            object["brightness"] = number(light.brightness);
            if (light.gel)
            {
                object["gel"] = color(*light.gel);
            }
            // (a sun's is what it is)
            if (light.efficacy && light.type != LightType::Directional)
            {
                object["efficacy"] = number(*light.efficacy);
            }
            // (a point and a directional light have no object to see)
            if (light.temperature && light.type != LightType::Point && light.type != LightType::Directional)
            {
                object["temperature"] = number(*light.temperature);
            }
            return object;
        }

        // The values that the sensor's kind of device has, where they aren't the defaults
        [[nodiscard]] json::value device(const DeviceModel& device, const raytracer::spectral::Sensor sensor)
        {
            const DeviceModel defaults;
            json::object object;
            const auto write = [&object](const char* const name, const Float value, const Float usual)
            {
                if (value != usual)
                {
                    object[name] = number(value);
                }
            };
            if (isIntensifier(sensor))
            {
                write("signalToNoise", device.signalToNoise, defaults.signalToNoise);
                write("resolution", device.resolution, defaults.resolution);
                write("haloDiameter", device.haloDiameter, defaults.haloDiameter);
                write("exposureTime", device.exposureTime, defaults.exposureTime);
                if (device.roundWindow != defaults.roundWindow)
                {
                    object["roundWindow"] = device.roundWindow;
                }
            }
            else
            {
                write("pixels", device.pixels, defaults.pixels);
                write("noise", device.noise, defaults.noise);
            }
            return object;
        }

        [[nodiscard]] json::value lens(const LensModel& lens)
        {
            json::object object;
            const LensModel defaults;
            if (lens.fNumber != defaults.fNumber)
            {
                object["fNumber"] = number(lens.fNumber);
            }
            if (lens.focusDistance)
            {
                object["focusDistance"] = number(*lens.focusDistance);
            }
            if (lens.sensorWidth != defaults.sensorWidth)
            {
                object["sensorWidth"] = number(lens.sensorWidth);
            }
            if (lens.blades != defaults.blades)
            {
                object["blades"] = lens.blades;
            }
            if (lens.diffraction != defaults.diffraction)
            {
                object["diffraction"] = lens.diffraction;
            }
            return object;
        }

        [[nodiscard]] json::value camera(const CameraModel& camera)
        {
            json::object object;
            object["position"] = numbers(camera.position);
            object["lookAt"] = numbers(camera.lookAt);
            if (camera.fieldOfView != CameraModel{}.fieldOfView)
            {
                object["fieldOfView"] = number(camera.fieldOfView);
            }
            if (camera.sensor != CameraModel{}.sensor)
            {
                object["sensor"] = nameOf(SensorNames, camera.sensor);
            }
            if (camera.palette)
            {
                object["palette"] = nameOf(Palettes, *camera.palette);
            }
            if (camera.automaticGain)
            {
                object["automaticGain"] = camera.automaticGain;
            }
            if (camera.temperatureRange)
            {
                object["temperatureRange"] = numbers(*camera.temperatureRange);
            }
            if (camera.device && hasDevice(camera.sensor))
            {
                object["device"] = device(*camera.device, camera.sensor);
            }
            if (camera.lens)
            {
                object["lens"] = lens(*camera.lens);
            }
            return object;
        }

        [[nodiscard]] json::value portal(const PortalModel& portal)
        {
            json::object object;
            const PortalModel defaults;
            if (!portal.name.empty())
            {
                object["name"] = text(portal.name);
            }
            object["position"] = numbers(portal.position);
            if (!allTrue(portal.rotation == defaults.rotation))
            {
                object["rotation"] = numbers(portal.rotation);
            }
            object["size"] = numbers(portal.size);
            return object;
        }

        // The orbit's values, those that differ from the defaults; needed: its distance and its period always, as a
        // further sun's
        void orbit(json::object& object, const OrbitModel& orbit, const OrbitModel& defaults, const bool needed)
        {
            const auto write = [&](const char* const key, const Float value, const Float standard, const bool always)
            {
                if (value != standard || always)
                {
                    object[key] = number(value);
                }
            };
            write("distance", orbit.distance, defaults.distance, needed);
            write("period", orbit.period, defaults.period, needed);
            write("inclination", orbit.inclination, defaults.inclination, false);
            write("node", orbit.node, defaults.node, false);
            write("start", orbit.start, defaults.start, false);
            write("eccentricity", orbit.eccentricity, defaults.eccentricity, false);
            write("nearest", orbit.nearest, defaults.nearest, false);
        }

        [[nodiscard]] json::value sun(const SunModel& sun, const bool first)
        {
            json::object object;
            const auto defaults = first ? SunModel::earths() : SunModel{};
            if (!sun.name.empty())
            {
                object["name"] = text(sun.name);
            }
            if (sun.temperature != defaults.temperature)
            {
                object["temperature"] = number(sun.temperature);
            }
            if (sun.radius != defaults.radius)
            {
                object["radius"] = number(sun.radius);
            }
            if (sun.brightness != defaults.brightness)
            {
                object["brightness"] = number(sun.brightness);
            }
            auto its = sun.orbit;
            if (first)
            {
                // (the plane that the others' are measured from)
                its.inclination = defaults.orbit.inclination;
                its.node = defaults.orbit.node;
            }
            orbit(object, its, defaults.orbit, !first);
            return object;
        }

        // (the values that the other surface has stay with the model alone)
        [[nodiscard]] json::value celestialBody(const CelestialBodyModel& body)
        {
            json::object object;
            const CelestialBodyModel defaults;
            const auto write = [&](const char* const key, const Float value, const Float standard)
            {
                if (value != standard)
                {
                    object[key] = number(value);
                }
            };
            if (!body.name.empty())
            {
                object["name"] = text(body.name);
            }
            if (body.around != defaults.around)
            {
                object["around"] = nameOf(OrbitCenters, body.around);
            }
            orbit(object, body.orbit, defaults.orbit, false);
            write("radius", body.radius, defaults.radius);
            object["surface"] = nameOf(SurfaceKinds, body.surface);
            if (body.color != defaults.color)
            {
                object["color"] = color(body.color);
            }
            object["seed"] = body.seed;
            write("brightness", body.brightness, defaults.brightness);
            if (body.surface == raytracer::sky::SurfaceKind::Rock)
            {
                write("plains", body.plains, defaults.plains);
                write("craters", body.craters, defaults.craters);
            }
            else
            {
                write("bands", body.bands, defaults.bands);
                write("turbulence", body.turbulence, defaults.turbulence);
            }
            write("axialTilt", body.axialTilt, defaults.axialTilt);
            write("rotationPeriod", body.rotationPeriod, defaults.rotationPeriod);
            if (body.rings)
            {
                const RingsModel standard;
                json::object rings;
                if (body.rings->inner != standard.inner)
                {
                    rings["inner"] = number(body.rings->inner);
                }
                if (body.rings->outer != standard.outer)
                {
                    rings["outer"] = number(body.rings->outer);
                }
                if (body.rings->color != standard.color)
                {
                    rings["color"] = color(body.rings->color);
                }
                if (body.rings->opacity != standard.opacity)
                {
                    rings["opacity"] = number(body.rings->opacity);
                }
                object["rings"] = std::move(rings);
            }
            return object;
        }

        [[nodiscard]] json::value stars(const StarsModel& stars)
        {
            const StarsModel defaults;
            json::object object;
            // (the seed also where it is the default: it is what the stars are)
            object["seed"] = stars.seed;
            const auto write = [&object](const char* const name, const Float value, const Float usual)
            {
                if (value != usual)
                {
                    object[name] = number(value);
                }
            };
            write("brightness", stars.brightness, defaults.brightness);
            write("galaxy", stars.galaxy, defaults.galaxy);
            write("galaxyTilt", stars.galaxyTilt, defaults.galaxyTilt);
            write("galaxyNode", stars.galaxyNode, defaults.galaxyNode);
            write("galaxyCenter", stars.galaxyCenter, defaults.galaxyCenter);
            return object;
        }

        [[nodiscard]] json::value clouds(const CloudsModel& clouds)
        {
            const auto usual = CloudsModel::of(clouds.kind);
            json::object object;
            if (!clouds.name.empty())
            {
                object["name"] = text(clouds.name);
            }
            // (the kind and the seed also where they are the defaults: they are what the clouds are)
            object["kind"] = nameOf(CloudKinds, clouds.kind);
            object["seed"] = clouds.seed;
            const auto write = [&object](const char* const name, const Float value, const Float usualValue)
            {
                if (value != usualValue)
                {
                    object[name] = number(value);
                }
            };
            write("cover", clouds.cover, usual.cover);
            write("height", clouds.height, usual.height);
            write("thickness", clouds.thickness, usual.thickness);
            write("size", clouds.size, usual.size);
            write("distance", clouds.distance, usual.distance);
            write("rain", clouds.rain, usual.rain);
            write("windSpeed", clouds.windSpeed, usual.windSpeed);
            write("windDirection", clouds.windDirection, usual.windDirection);
            return object;
        }

        [[nodiscard]] json::value background(const BackgroundModel& background)
        {
            json::object object;
            const BackgroundModel defaults;
            // (the portals of a colour that is no environment light stay with the model alone)
            if (background.isEnvironmentLight() && !background.portals.empty())
            {
                json::array portals;
                for (const auto& item : background.portals)
                {
                    portals.emplace_back(portal(item));
                }
                object["portals"] = std::move(portals);
            }
            if (background.kind == BackgroundKind::Color)
            {
                object["color"] = color(background.color);
                if (background.brightness != defaults.brightness)
                {
                    object["brightness"] = number(background.brightness);
                }
                if (background.environmentLight)
                {
                    object["environmentLight"] = true;
                }
                return object;
            }
            if (background.kind == BackgroundKind::Sky)
            {
                json::object sky;
                if (background.latitude != defaults.latitude)
                {
                    sky["latitude"] = number(background.latitude);
                }
                if (background.day != defaults.day)
                {
                    sky["day"] = number(background.day);
                }
                if (background.time != defaults.time)
                {
                    sky["time"] = number(background.time);
                }
                if (background.axialTilt != defaults.axialTilt)
                {
                    sky["axialTilt"] = number(background.axialTilt);
                }
                if (background.north != defaults.north)
                {
                    sky["north"] = number(background.north);
                }
                if (background.turbidity != defaults.turbidity)
                {
                    sky["turbidity"] = number(background.turbidity);
                }
                if (background.ground != defaults.ground)
                {
                    sky["ground"] = color(background.ground);
                }
                if (background.brightness != defaults.brightness)
                {
                    sky["brightness"] = number(background.brightness);
                }
                if (!background.air)
                {
                    sky["air"] = false;
                    if (background.environmentLight)
                    {
                        object["environmentLight"] = true;
                    }
                }
                if (background.sun != defaults.sun)
                {
                    sky["sun"] = sun(background.sun, true);
                }
                if (!background.suns.empty())
                {
                    json::array suns;
                    for (const auto& item : background.suns)
                    {
                        suns.emplace_back(sun(item, false));
                    }
                    sky["suns"] = std::move(suns);
                }
                if (!background.bodies.empty())
                {
                    json::array bodies;
                    for (const auto& item : background.bodies)
                    {
                        bodies.emplace_back(celestialBody(item));
                    }
                    sky["bodies"] = std::move(bodies);
                }
                if (background.stars)
                {
                    sky["stars"] = stars(*background.stars);
                }
                if (background.airglow != BackgroundModel{}.airglow)
                {
                    sky["airglow"] = number(background.airglow);
                }
                // (without air a sky has none)
                if (background.air && !background.clouds.empty())
                {
                    json::array layers;
                    for (const auto& item : background.clouds)
                    {
                        layers.emplace_back(clouds(item));
                    }
                    sky["clouds"] = std::move(layers);
                }
                object["sky"] = std::move(sky);
                return object;
            }
            json::object environment;
            environment["texture"] = text(background.texture);
            environment["projection"] = nameOf(Projections, background.projection);
            if (background.horizonRadius != BackgroundModel{}.horizonRadius)
            {
                environment["horizonRadius"] = number(background.horizonRadius);
            }
            if (!allTrue(background.rotation == BackgroundModel{}.rotation))
            {
                environment["rotation"] = numbers(background.rotation);
            }
            if (background.brightness != BackgroundModel{}.brightness)
            {
                environment["brightness"] = number(background.brightness);
            }
            object["environment"] = std::move(environment);
            return object;
        }

        // The values without an effect (the place of a fog that is everywhere, the base height without a falloff, the
        // wisps' size without wisps) stay with the model alone
        [[nodiscard]] json::value fog(const FogModel& fog)
        {
            json::object object;
            const FogModel defaults;
            if (!fog.name.empty())
            {
                object["name"] = text(fog.name);
            }
            object["distance"] = number(fog.distance);
            if (fog.color != defaults.color)
            {
                object["color"] = color(fog.color);
            }
            if (fog.dropletSize != defaults.dropletSize)
            {
                object["dropletSize"] = number(fog.dropletSize);
            }
            if (fog.anisotropy != defaults.anisotropy)
            {
                object["anisotropy"] = number(fog.anisotropy);
            }
            if (fog.shape != raytracer::FogShape::Everywhere)
            {
                object["shape"] = nameOf(FogShapes, fog.shape);
                object["position"] = numbers(fog.position);
                if (anyTrue(fog.rotation != defaults.rotation))
                {
                    object["rotation"] = numbers(fog.rotation);
                }
                if (fog.shape == raytracer::FogShape::Form)
                {
                    object["form"] = form(fog.form);
                    if (anyTrue(fog.scale != defaults.scale))
                    {
                        object["scale"] = broadcastNumbers(fog.scale);
                    }
                }
                else
                {
                    object["size"] = broadcastNumbers(fog.size);
                }
                if (fog.softness != defaults.softness)
                {
                    object["softness"] = number(fog.softness);
                }
            }
            if (fog.falloffHeight != defaults.falloffHeight)
            {
                object["falloffHeight"] = number(fog.falloffHeight);
                if (fog.baseHeight != defaults.baseHeight)
                {
                    object["baseHeight"] = number(fog.baseHeight);
                }
            }
            if (fog.wisps != defaults.wisps)
            {
                object["wisps"] = number(fog.wisps);
                if (fog.wispSize != defaults.wispSize)
                {
                    object["wispSize"] = number(fog.wispSize);
                }
                if (fog.wispSeed != defaults.wispSeed)
                {
                    object["wispSeed"] = fog.wispSeed;
                }
            }
            return object;
        }

        // ---- printing

        void appendNumber(std::string& text, const double value)
        {
            std::array<char, 64> buffer{};
            const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
            text.append(buffer.data(), end);
        }

        // The value on one line, with a space after commas and colons
        void appendCompact(std::string& text, const json::value& value)
        {
            switch (value.kind())
            {
            case json::kind::object:
                {
                    text += '{';
                    auto first = true;
                    for (const auto& member : value.get_object())
                    {
                        text += first ? "" : ", ";
                        first = false;
                        text += json::serialize(json::string{member.key()});
                        text += ": ";
                        appendCompact(text, member.value());
                    }
                    text += '}';
                    break;
                }
            case json::kind::array:
                {
                    text += '[';
                    auto first = true;
                    for (const auto& element : value.get_array())
                    {
                        text += first ? "" : ", ";
                        first = false;
                        appendCompact(text, element);
                    }
                    text += ']';
                    break;
                }
            case json::kind::double_: appendNumber(text, value.get_double());
                break;
            default: text += json::serialize(value);
                break;
            }
        }

        constexpr ASizeT LineWidth = 120;
        constexpr ASizeT IndentWidth = 2;

        // The value starting at the column: on one line where it fits, otherwise its members or elements one per line
        void appendPretty(std::string& text, const json::value& value, const ASizeT indent, const ASizeT column)
        {
            std::string compact;
            appendCompact(compact, value);
            if (const auto container = value.is_object() || value.is_array();
                !container || column + compact.size() + 1 <= LineWidth)
            {
                text += compact;
                return;
            }
            const std::string inner(indent + IndentWidth, ' ');
            if (value.is_object())
            {
                text += "{\n";
                auto first = true;
                for (const auto& member : value.get_object())
                {
                    text += first ? "" : ",\n";
                    first = false;
                    const auto key = json::serialize(json::string{member.key()});
                    text += inner + key + ": ";
                    appendPretty(text, member.value(), indent + IndentWidth, inner.size() + key.size() + 2);
                }
                text += "\n" + std::string(indent, ' ') + "}";
                return;
            }
            text += "[\n";
            auto first = true;
            for (const auto& element : value.get_array())
            {
                text += first ? "" : ",\n";
                first = false;
                text += inner;
                appendPretty(text, element, indent + IndentWidth, inner.size());
            }
            text += "\n" + std::string(indent, ' ') + "]";
        }
    }

    std::expected<SceneModel, std::string> readSceneJson(const std::string_view text)
    {
        json::parse_options options;
        options.allow_comments = true;
        options.allow_trailing_commas = true;
        options.numbers = json::number_precision::precise;
        // CSG forms nested as deep as they may: three levels each (the form, its operands, an operand), below the
        // object's four and above its placement's two (Boost.JSON's default is 32)
        options.max_depth = 64;
        boost::system::error_code error;
        const auto parsed = json::parse(json::string_view{text.data(), text.size()}, error, {}, options);
        if (error)
        {
            return std::unexpected("not valid JSON: " + error.message());
        }
        Reader reader;
        auto scene = reader.scene(parsed);
        if (!reader.ok())
        {
            return std::unexpected(reader.error);
        }
        return scene;
    }

    std::string writeSceneJson(const SceneModel& model)
    {
        json::object object;
        object["$schema"] = "scene.schema.json";
        object["name"] = text(model.name);
        if (!model.description.empty())
        {
            object["description"] = text(model.description);
        }
        if (model.camera != CameraModel{})
        {
            object["camera"] = camera(model.camera);
        }
        object["background"] = background(model.background);
        json::object ambient;
        if (model.ambient.backgroundShare)
        {
            // (in place of the colour and the brightness, which stay with the model alone)
            ambient["backgroundShare"] = number(*model.ambient.backgroundShare);
        }
        else
        {
            ambient["color"] = color(model.ambient.color);
            ambient["brightness"] = number(model.ambient.brightness);
        }
        object["ambient"] = std::move(ambient);
        if (!model.fogs.empty())
        {
            json::array fogs;
            for (const auto& fogModel : model.fogs)
            {
                fogs.push_back(fog(fogModel));
            }
            object["fog"] = std::move(fogs);
        }
        if (model.heat != HeatModel{})
        {
            json::object heat;
            heat["air"] = number(model.heat.air);
            if (model.heat.sky)
            {
                heat["sky"] = number(*model.heat.sky);
            }
            if (model.heat.wind != HeatModel{}.wind)
            {
                heat["wind"] = number(model.heat.wind);
            }
            if (model.heat.whiteIlluminance)
            {
                heat["whiteIlluminance"] = number(*model.heat.whiteIlluminance);
            }
            if (model.heat.unitsPerMeter != HeatModel{}.unitsPerMeter)
            {
                heat["unitsPerMeter"] = number(model.heat.unitsPerMeter);
            }
            if (model.heat.dailyRange != HeatModel{}.dailyRange)
            {
                heat["dailyRange"] = number(model.heat.dailyRange);
            }
            if (model.heat.pressure)
            {
                heat["pressure"] = number(*model.heat.pressure);
            }
            if (model.heat.humidity != HeatModel{}.humidity)
            {
                heat["humidity"] = number(model.heat.humidity);
            }
            object["heat"] = std::move(heat);
        }
        json::array lights;
        for (const auto& lightModel : model.lights)
        {
            lights.push_back(light(lightModel));
        }
        object["lights"] = std::move(lights);
        json::array objects;
        for (const auto& objectModel : model.objects)
        {
            objects.push_back(sceneObject(objectModel));
        }
        object["objects"] = std::move(objects);

        std::string text;
        appendPretty(text, object, 0, 0);
        text += '\n';
        return text;
    }
}
