#include "scenemodel_tests.h"

#include "changed_forms.h"

#include <jsoncons/json.hpp>
#include <jsoncons_ext/jsonschema/jsonschema.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

// data/scenes/scene.schema.json, checked by a JSON Schema validator (jsoncons): the schema against the draft 2020-12
// meta-schema, the scene files and the writer's output against the schema, and the reader's rejections
namespace scenemodel::test
{
    namespace
    {
        namespace jsonschema = jsoncons::jsonschema;
        using Schema = jsonschema::json_schema<jsoncons::json>;

        std::wstring wide(const std::string_view text)
        {
            return {text.begin(), text.end()};
        }

        std::string readFile(const std::filesystem::path& path)
        {
            std::ifstream file{path, std::ios::binary};
            std::ostringstream text;
            text << file.rdbuf();
            return text.str();
        }

        jsoncons::json schemaJson()
        {
            return jsoncons::json::parse(readFile(std::filesystem::path{SCENES_DIRECTORY} / "scene.schema.json"));
        }

        Schema sceneSchema()
        {
            return jsonschema::make_json_schema(schemaJson());
        }

        // What the schema finds wrong with the instance, a line each: where, and what; empty for a valid one
        std::string violations(const Schema& schema, const jsoncons::json& instance)
        {
            std::string found;
            schema.validate(instance, [&found](const jsonschema::validation_message& message)
            {
                found += message.instance_location().to_string() + ": " + message.message() + "\n";
                return jsonschema::walk_state::advance;
            });
            return found;
        }

        // A scene with one of each kind of thing the files hold, away from the defaults
        SceneModel everyKind()
        {
            SceneModel scene;
            scene.name = "every kind";
            scene.description = "a note";
            scene.camera = {Float3(1.f, 1.5f, 4.f), Float3(0.f, 0.5f, 0.f), 35.f};
            scene.background.kind = BackgroundKind::Environment;
            scene.background.texture = "env_eso_bright_night_at_paranal";
            scene.background.projection = raytracer::EnvironmentProjection::AllSkyFisheye;
            scene.background.horizonRadius = 0.43f;
            scene.ambient = {Color::blackbody(4000.f), 0.05f};

            for (const auto type :
                 {LightType::Point, LightType::Sphere, LightType::Box, LightType::Directional, LightType::Spot})
            {
                LightModel light;
                light.name = "light";
                light.type = type;
                light.position = Float3(1.f, 2.f, 3.f);
                light.direction = Float3(-1.f, 2.f, 1.f);
                light.angularRadius = 0.27f;
                light.radius = 0.2f;
                light.size = Float3(1.f, 0.f, 0.5f);
                light.rotation = Float3(10.f, 20.f, 30.f);
                light.emittingFaces = LightModel::faceBit(1, false) | LightModel::faceBit(2, true);
                light.target = Float3(0.f, 0.f, 1.f);
                light.roll = 10.f;
                light.spot.emitter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.1f, 0.05f)};
                light.spot.filter = SpotFilter::Honeycomb;
                light.spot.cutoffAngle = 40.f;
                light.color = Color{ColorSpace::XyY, Float3(0.4f, 0.4f, 1.f)};
                light.brightness = 0.5f;
                scene.lights.push_back(light);
            }
            for (const auto& form : plainAndChangedForms())
            {
                if (form.kind != FormKind::Plane)
                {
                    LightModel light;
                    light.type = LightType::Form;
                    light.form = form;
                    light.scale = Float3(0.5f, 0.1f, 0.5f);
                    light.rotation = Float3(10.f, 20.f, 30.f);
                    scene.lights.push_back(light);
                }
            }
            scene.lights[0].color = Color{ColorSpace::SRGB, Float3(1.f, 128.f / 255.f, 0.f)};
            scene.lights[1].color = Color::illuminant(ColorSpace::D65);
            scene.lights[2].color = Color{ColorSpace::HSV, Float3(30.f, 0.5f, 1.f)};

            auto forms = plainAndChangedForms();
            forms.push_back({FormKind::Mesh, raytracer::BoxTextureMapping::PerFace, "teapot", 0.6f});
            for (const auto& form : forms)
            {
                ObjectModel object;
                object.name = "object";
                object.form = form;
                object.placement = {
                    Float3(0.5f, -1.f, 0.5f), Float3(0.f, -30.f, 0.f), Float3(0.96f, -0.28f, -1.2f), Anchor::Bottom
                };
                object.textureTransform = {Float2(0.5f, 2.f), 30.f, Float2(0.1f, 0.2f)};
                scene.objects.push_back(object);
            }
            auto& material = scene.objects[0].material;
            material.type = MaterialType::Plastic;
            material.color = Color{ColorSpace::XYZ, Float3(0.2f, 0.3f, 0.4f)};
            material.specular = 0.05f;
            material.roughness = 0.3f;
            material.ior = 1.2f;
            material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product(
                {ChannelModel::image("marble"), ChannelModel::constant(Color::linearSRGB(0.4f, 0.6f, 1.f))}
            );
            auto noise = ChannelModel::noiseOf(NoiseKind::Simplex, 8);
            noise.seed = 7;
            material.channelOverride(MaterialChannel::Roughness) = noise;
            auto earth = ChannelModel::image("earth");
            earth.linear = true;
            earth.wrap = raytracer::TextureWrap::ClampV;
            material.channelOverride(MaterialChannel::Specular) = earth;
            material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            material.channelOverride(MaterialChannel::Reflectance) = ChannelModel::constant(Color::grey(0.5f));
            scene.objects[1].material.type = MaterialType::Dielectric;
            scene.objects[1].material.ior = 2.42f;
            scene.objects[1].material.absorption = Float3(0.9f, 0.35f, 0.1f);
            scene.objects[2].material.type = MaterialType::Emissive;
            scene.objects[3].material.type = MaterialType::Metal;
            return scene;
        }
    }

    TEST_CLASS (SceneSchemaTest)
    {
        public
        :
        // The draft 2020-12 meta-schema accepts it, and it compiles (make_json_schema throws where it doesn't)
        TEST_METHOD(isAValidSchema)
        {
            const auto meta = jsonschema::make_json_schema(
                jsonschema::draft202012::schema_draft202012<jsoncons::json>::get_schema()
            );
            const auto found = violations(meta, schemaJson());
            Assert::IsTrue(found.empty(), wide(found).c_str(), LINE_INFO());
            const auto schema = sceneSchema();
            Assert::IsTrue(schema.is_valid(jsoncons::json::parse("{}")), L"the empty scene", LINE_INFO());
        }

        TEST_METHOD(acceptsEverySceneFile)
        {
            const auto schema = sceneSchema();
            auto count = Zero<ASizeT>();
            for (const auto& entry : std::filesystem::directory_iterator{SCENES_DIRECTORY})
            {
                if (entry.path().extension() != ".json" || entry.path().filename() == "scene.schema.json")
                {
                    continue;
                }
                const auto found = violations(schema, jsoncons::json::parse(readFile(entry.path())));
                Assert::IsTrue(found.empty(), wide(entry.path().filename().string() + "\n" + found).c_str(),
                               LINE_INFO());
                ++count;
            }
            Assert::IsTrue(count >= ASizeT{6}, L"the scene files", LINE_INFO());
        }

        TEST_METHOD(acceptsWhatTheWriterWrites)
        {
            const auto text = writeSceneJson(everyKind());
            const auto found = violations(sceneSchema(), jsoncons::json::parse(text));
            Assert::IsTrue(found.empty(), wide(found + text).c_str(), LINE_INFO());
        }

        // What the reader rejects (of valid JSON), the schema rejects too
        TEST_METHOD(rejectsWhatTheReaderRejects)
        {
            const auto schema = sceneSchema();
            for (const std::string_view text : {
                     R"({"name": 3})",
                     R"({"camera": {"fieldOfView": 180}})",
                     R"({"camera": {"target": [0, 0, 0]}})",
                     R"({"background": {"color": {"srgb": "#ff8000"}, "environment": {"texture": "sky"}}})",
                     R"({"background": {"environment": {"projection": "mirror-ball"}}})",
                     R"({"ambient": {"brightness": -1}})",
                     R"({"lights": [{"type": "lamp"}]})",
                     R"({"lights": [{"position": [0, 0, 0]}]})",
                     R"({"lights": [{"type": "point", "radius": 1}]})",
                     R"({"lights": [{"type": "box", "faces": ["+w"]}]})",
                     R"({"lights": [{"type": "point", "color": {"rgb": [1, 1, 1]}}]})",
                     R"({"lights": [{"type": "point", "color": {"srgb": "#ff80"}}]})",
                     R"({"lights": [{"type": "point", "color": {"illuminant": "F2"}}]})",
                     R"({"lights": [{"type": "spot", "radius": 1}]})",
                     R"({"lights": [{"type": "spot", "emitter": {"shape": "disc", "size": 1}}]})",
                     R"({"lights": [{"type": "spot", "shutter": {"shape": "oval"}}]})",
                     R"({"lights": [{"type": "spot", "shutter": {"shape": "rectangle", "size": [1, -1]}}]})",
                     R"({"lights": [{"type": "spot", "length": -0.1}]})",
                     R"({"lights": [{"type": "spot", "filter": "grid"}]})",
                     R"({"lights": [{"type": "spot", "filter": {"type": "honeycomb", "cutoffAngle": 90}}]})",
                     R"({"lights": [{"type": "spot", "filter": {"cutoffAngle": 30}}]})",
                     R"({"lights": [{"type": "spot", "housing": "yes"}]})",
                     R"({"lights": [{"type": "spot", "focus": 0}]})",
                     R"({"lights": [{"type": "spot", "tilt": [90, 0]}]})",
                     R"({"lights": [{"type": "spot", "tilt": [10]}]})",
                     R"({"lights": [{"type": "spot", "barnDoors": {"size": [0.1, -0.1]}}]})",
                     R"({"lights": [{"type": "spot", "barnDoors": {"distance": -1}}]})",
                     R"({"lights": [{"type": "spot", "barnDoors": {"width": 1}}]})",
                     R"({"lights": [{"type": "spot", "gobo": {"plane": "gate"}}]})",
                     R"({"lights": [{"type": "spot", "gobo": {"texture": "window", "plane": "lens"}}]})",
                     R"({"lights": [{"type": "spot", "gel": "red"}]})",
                     R"({"lights": [{"type": "spot", "reflector": "mirror"}]})",
                     R"({"lights": [{"type": "disc", "length": 1}]})",
                     R"({"lights": [{"type": "disc", "radius": 0}]})",
                     R"({"lights": [{"type": "tube", "twoSided": true}]})",
                     R"({"lights": [{"type": "tube", "length": -1}]})",
                     R"({"lights": [{"type": "form"}]})",
                     R"({"lights": [{"type": "form", "form": "plane"}]})",
                     R"({"lights": [{"type": "form", "form": {"type": "plane"}}]})",
                     R"({"lights": [{"type": "form", "form": "mesh"}]})",
                     R"({"lights": [{"type": "form", "form": {"type": "torus", "tubeRadius": 0.6}}]})",
                     R"({"lights": [{"type": "form", "form": "torus", "scale": 0}]})",
                     R"({"lights": [{"type": "form", "form": "torus", "scale": [1, -1, 1]}]})",
                     R"({"lights": [{"type": "form", "form": "torus", "radius": 1}]})",
                     R"({"lights": [{"type": "point", "form": "torus"}]})",
                     R"({"lights": [{"type": "photometric", "profile": 3}]})",
                     R"({"lights": [{"type": "photometric", "radius": 1}]})",
                     R"({"lights": [{"type": "point", "anchor": [0, 1, 0]}]})",
                     R"({"lights": [{"type": "directional", "anchor": [0, 1]}]})",
                     R"({"objects": [{"name": "x"}]})",
                     R"({"objects": [{"form": "sphere", "colour": 1}]})",
                     R"({"objects": [{"form": {"type": "mesh"}}]})",
                     R"({"objects": [{"form": "prism"}]})",
                     R"({"objects": [{"form": {"type": "disc", "radius": 1}}]})",
                     R"({"objects": [{"form": {"type": "cone", "topRadius": -1}}]})",
                     R"({"objects": [{"form": {"type": "capsule", "radius": 1.5}}]})",
                     R"({"objects": [{"form": {"type": "round-cone", "topRadius": 0}}]})",
                     R"({"objects": [{"form": {"type": "round-box", "size": [1, 0, 1]}}]})",
                     R"({"objects": [{"form": {"type": "round-box", "rounding": -0.1}}]})",
                     R"({"objects": [{"form": {"type": "rounded-cylinder", "radius": 0}}]})",
                     R"({"objects": [{"form": {"type": "torus", "tubeRadius": 0.6}}]})",
                     R"({"objects": [{"form": {"type": "torus", "angle": 90}}]})",
                     R"({"objects": [{"form": {"type": "capped-torus", "angle": 361}}]})",
                     R"({"objects": [{"form": {"type": "link", "width": 2.5}}]})",
                     R"({"objects": [{"form": {"type": "pyramid", "topSize": [1, -1]}}]})",
                     R"({"objects": [{"form": {"type": "wedge", "topSize": 1}}]})",
                     R"({"objects": [{"form": {"type": "goursat", "hollowness": 1}}]})",
                     R"({"objects": [{"form": "sphere", "placement": {"translation": [1, 2]}}]})",
                     R"({"objects": [{"form": "box", "placement": {"scale": [1, 0, 1]}}]})",
                     R"({"objects": [{"form": "box", "placement": {"scale": 0}}]})",
                     R"({"objects": [{"form": "sphere", "material": {"type": "glass"}}]})",
                     R"({"objects": [{"form": "sphere", "material": {"channels": {"diffuse": 1}}}]})",
                     R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"noise": "perlin", "octaves": 9}}}}]})",
                     R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"noise": "perlin", "seed": 2000000000}}}}]})",
                     R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": "noise"}}}]})",
                 })
            {
                Assert::IsFalse(readSceneJson(text).has_value(), wide(text).c_str(), LINE_INFO());
                Assert::IsFalse(violations(schema, jsoncons::json::parse(text)).empty(), wide(text).c_str(),
                                LINE_INFO());
            }
        }
    };
}
