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
            scene.camera = {
                Float3(One<Float>(), OneHalf<Float>(), static_cast<Float>(4)),
                Float3(Zero<Float>(), Half<Float>(), Zero<Float>()), static_cast<Float>(35)
            };
            scene.background.kind = BackgroundKind::Environment;
            scene.background.texture = "env_eso_bright_night_at_paranal";
            scene.background.projection = raytracer::EnvironmentProjection::AllSkyFisheye;
            scene.background.horizonRadius = static_cast<Float>(0.43);
            scene.background.rotation = Float3(static_cast<Float>(-5), static_cast<Float>(120), Zero<Float>());
            scene.background.brightness = static_cast<Float>(2.5);
            PortalModel window;
            window.name = "window";
            window.position = Float3(static_cast<Float>(-4), static_cast<Float>(1.7), Half<Float>());
            window.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            window.size = Float2(static_cast<Float>(8.2), static_cast<Float>(3.4));
            scene.background.portals = {window, PortalModel{}};
            scene.ambient = {Color::blackbody(static_cast<Float>(4000)), static_cast<Float>(0.05)};
            FogModel mist;
            mist.name = "ground mist";
            mist.distance = static_cast<Float>(12);
            mist.anisotropy = static_cast<Float>(0.4);
            mist.falloffHeight = Half<Float>();
            mist.baseHeight = NegativeOne<Float>();
            FogModel steam;
            steam.distance = Two<Float>();
            steam.color = Color::linearSRGB(static_cast<Float>(0.8), static_cast<Float>(0.6), static_cast<Float>(0.4));
            steam.shape = raytracer::FogShape::Ellipsoid;
            steam.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            steam.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            steam.size = Float3(Two<Float>(), static_cast<Float>(4), static_cast<Float>(6));
            steam.softness = static_cast<Float>(0.7);
            steam.wisps = Half<Float>();
            steam.wispSize = static_cast<Float>(0.3);
            steam.wispSeed = 9;
            FogModel smoke;
            smoke.color = Color::grey(static_cast<Float>(0.1));
            smoke.shape = raytracer::FogShape::Box;
            smoke.size = Float3(static_cast<Float>(3));
            FogModel hollow;
            hollow.name = "hollow";
            hollow.shape = raytracer::FogShape::Form;
            hollow.position = Float3(One<Float>(), Zero<Float>(), Two<Float>());
            hollow.rotation = Float3(Zero<Float>(), static_cast<Float>(30), Zero<Float>());
            hollow.scale = Float3(One<Float>(), Half<Float>(), Two<Float>());
            scene.fogs = {mist, steam, smoke, hollow};

            for (const auto type :
                 {LightType::Point, LightType::Sphere, LightType::Box, LightType::Directional, LightType::Spot})
            {
                LightModel light;
                light.name = "light";
                light.type = type;
                light.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
                light.direction = Float3(NegativeOne<Float>(), Two<Float>(), One<Float>());
                light.angularRadius = static_cast<Float>(0.27);
                light.radius = static_cast<Float>(0.2);
                light.size = Float3(One<Float>(), Zero<Float>(), Half<Float>());
                light.rotation = Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30));
                light.emittingFaces = LightModel::faceBit(1, false) | LightModel::faceBit(2, true);
                light.target = OneZ<Float3>();
                light.roll = static_cast<Float>(10);
                light.spot.emitter = {
                    SpotOutlineShape::Rectangle, Zero<Float>(),
                    Float2(static_cast<Float>(0.1), static_cast<Float>(0.05))
                };
                light.spot.filter = SpotFilter::Honeycomb;
                light.spot.cutoffAngle = static_cast<Float>(40);
                light.color =
                    Color{ColorSpace::XyY, Float3(static_cast<Float>(0.4), static_cast<Float>(0.4), One<Float>())};
                light.brightness = Half<Float>();
                scene.lights.push_back(light);
            }
            for (const auto& opening :
                 {PhotometricOpeningModel{},
                  PhotometricOpeningModel{PhotometricOpeningKind::Profile},
                  PhotometricOpeningModel{PhotometricOpeningKind::Profile, static_cast<Float>(100)},
                  PhotometricOpeningModel{
                      PhotometricOpeningKind::Rectangle, One<Float>(),
                      Float2(static_cast<Float>(1.2), static_cast<Float>(0.3))
                  },
                  PhotometricOpeningModel{PhotometricOpeningKind::Ellipse, One<Float>(), Float2(Half<Float>())}})
            {
                LightModel light;
                light.name = "luminaire";
                light.type = LightType::Photometric;
                light.target = OneZ<Float3>();
                light.roll = static_cast<Float>(10);
                light.profile = "panel";
                light.opening = opening;
                scene.lights.push_back(light);
            }
            for (const auto& form : plainAndChangedForms())
            {
                if (form.kind != FormKind::Plane && form.kind != FormKind::CSG && form.kind != FormKind::CSGLayer)
                {
                    LightModel light;
                    light.type = LightType::Form;
                    light.form = form;
                    light.scale = Float3(Half<Float>(), static_cast<Float>(0.1), Half<Float>());
                    light.rotation = Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30));
                    scene.lights.push_back(light);
                }
            }
            scene.lights[0].color =
                Color{ColorSpace::SRGB, Float3(One<Float>(), static_cast<Float>(128.0 / 255.0), Zero<Float>())};
            scene.lights[1].color = Color::illuminant(ColorSpace::D65);
            scene.lights[2].color = Color{ColorSpace::HSV, Float3(static_cast<Float>(30), Half<Float>(), One<Float>())};
            // an emission written into the scene, a parametric one and a parametric gel
            scene.lights[3].color = Color::ofEmission(std::make_shared<const SpectrumTable>(
                SpectrumTable{{}, static_cast<Float>(400), static_cast<Float>(10), {Half<Float>(), One<Float>()}}
            ));
            auto bands = SpectrumShape{};
            bands.bands.push_back({static_cast<Float>(450), static_cast<Float>(20), Half<Float>()});
            bands.bands.emplace_back();
            scene.lights[4].color =
                Color::ofEmission(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(std::move(bands))));
            auto edges = SpectrumShape{};
            edges.edges.push_back({static_cast<Float>(500), Zero<Float>(), static_cast<Float>(0.1), Half<Float>()});
            edges.edges.emplace_back();
            scene.lights[4].gel =
                Color::ofSpectrum(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(std::move(edges))));
            scene.lights[5].gel =
                Color::ofSpectrum(std::make_shared<const SpectrumTable>(SpectrumTable::ofShape(SpectrumShape{})));

            auto forms = plainAndChangedForms();
            FormModel teapot;
            teapot.kind = FormKind::Mesh;
            teapot.boxMapping = raytracer::BoxTextureMapping::PerFace;
            teapot.mesh = "teapot";
            teapot.fit = static_cast<Float>(0.6);
            forms.push_back(teapot);
            for (const auto& form : forms)
            {
                ObjectModel object;
                object.name = "object";
                object.form = form;
                if (form.kind == FormKind::Mesh)
                {
                    object.meshMaterials.push_back({"lid", MaterialModel{}});
                }
                object.placement = {
                    Float3(Half<Float>(), NegativeOne<Float>(), Half<Float>()),
                    Float3(Zero<Float>(), static_cast<Float>(-30), Zero<Float>()),
                    Float3(static_cast<Float>(0.96), static_cast<Float>(-0.28), static_cast<Float>(-1.2)),
                    Anchor::Bottom
                };
                object.textureTransform = {
                    Float2(Half<Float>(), Two<Float>()), static_cast<Float>(30),
                    Float2(static_cast<Float>(0.1), static_cast<Float>(0.2))
                };
                if (form.kind == FormKind::Landscape)
                {
                    PlantsModel trees;
                    trees.name = "trees";
                    trees.plant = treePreset(TreePreset::Birch);
                    trees.seed = 4;
                    trees.variants = 2;
                    trees.dead = static_cast<Float>(0.2);
                    trees.plant.form.tree.condition = {
                        .shade = static_cast<Float>(0.3), .drought = static_cast<Float>(0.1),
                        .yearsDead = One<Float>(), .yearsToRot = Two<Float>(), .mossYears = Two<Float>(),
                        .fungi = One<Float>(), .storm = {}, .anchorage = Two<Float>(), .strength = Two<Float>()
                    };
                    object.storm = {Two<Float>(), Two<Float>(), Two<Float>()};
                    trees.spacing = Half<Float>();
                    trees.leastSize = Half<Float>();
                    trees.lowest = static_cast<Float>(0.1);
                    trees.flattest = static_cast<Float>(5);
                    PlantsModel stones;
                    stones.plant.form = FormModel::of(FormKind::Sphere);
                    stones.leastSize = static_cast<Float>(0.1);
                    stones.mostSize = stones.leastSize;
                    object.plants = {trees, stones};
                    object.placement.anchor = Anchor::Ground;
                }
                scene.objects.push_back(object);
            }
            auto& material = scene.objects[0].material;
            material.type = MaterialType::Plastic;
            material.color = Color{
                ColorSpace::XYZ, Float3(static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(0.4))
            };
            material.specular = static_cast<Float>(0.05);
            material.roughness = static_cast<Float>(0.3);
            material.ior = static_cast<Float>(1.2);
            material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product(
                {ChannelModel::image("marble"),
                 ChannelModel::constant(
                     Color::linearSRGB(static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>())
                 )}
            );
            auto noise = ChannelModel::noiseOf(NoiseKind::Simplex, 8);
            noise.seed = 7;
            material.channelOverride(MaterialChannel::Roughness) = noise;
            auto earth = ChannelModel::image("earth");
            earth.linear = true;
            earth.wrap = raytracer::TextureWrap::ClampV;
            earth.imageChannel = raytracer::ImageChannel::Blue;
            material.channelOverride(MaterialChannel::Specular) = earth;
            material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            material.channelOverride(MaterialChannel::Reflectance) = ChannelModel::constant(Color::grey(Half<Float>()));
            // a measured spectrum written into the scene (one of a file needs the file)
            material.channelOverride(MaterialChannel::Translucency) = ChannelModel::constant(
                Color::ofSpectrum(std::make_shared<const SpectrumTable>(
                    SpectrumTable{{}, static_cast<Float>(400), static_cast<Float>(10), {Half<Float>(), One<Float>()}}
                ))
            );
            scene.objects[1].material.type = MaterialType::Dielectric;
            scene.objects[1].material.ior = static_cast<Float>(2.42);
            scene.objects[1].material.absorptionColor =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.35), static_cast<Float>(0.1));
            scene.objects[1].material.absorptionDistance = Half<Float>();
            scene.objects[1].material.filmThickness = static_cast<Float>(350);
            scene.objects[1].material.filmIor = static_cast<Float>(1.4);
            scene.objects[1].material.channelOverride(MaterialChannel::Film) = noise;
            scene.objects[2].material.type = MaterialType::Emissive;
            scene.objects[3].material.type = MaterialType::Metal;
            auto& translucent = scene.objects[4].material;
            translucent.type = MaterialType::Translucent;
            translucent.translucency = static_cast<Float>(0.7);
            translucent.channelOverride(MaterialChannel::Translucency) = noise;
            translucent.sheen = static_cast<Float>(0.04);
            // (one more object: the references above end here)
            auto leaf = scene.objects[2];
            leaf.material.type = MaterialType::Translucent;
            leaf.material.transmitted =
                Color::linearSRGB(static_cast<Float>(0.1), static_cast<Float>(0.3), Zero<Float>());
            scene.objects.push_back(leaf);
            auto& jade = scene.objects[5].material;
            jade.type = MaterialType::Subsurface;
            jade.subsurfaceMethod = ScatteringMethod::RandomWalk;
            jade.anisotropy = -MaterialModel::MaxAnisotropy;
            jade.scatteringDistance = static_cast<Float>(0.3);
            jade.scatteringTint = Color{ColorSpace::HSV, Float3(static_cast<Float>(120), Half<Float>(), One<Float>())};
            auto& milkGlass = scene.objects[6].material;
            milkGlass.type = MaterialType::Dielectric;
            milkGlass.ior = OneHalf<Float>();
            milkGlass.cloudiness = One<Float>();
            milkGlass.subsurfaceMethod = ScatteringMethod::RandomWalk;
            milkGlass.anisotropy = MaterialModel::MaxAnisotropy;
            auto& painted = scene.objects[7].material;
            painted.type = MaterialType::Plastic;
            painted.metalness = static_cast<Float>(0.4);
            painted.channelOverride(MaterialChannel::Metalness) = noise;

            // beyond the visible, and what a thermal camera sees
            scene.camera.sensor = raytracer::spectral::Sensor::Thermal;
            scene.camera.palette = raytracer::color::Palette::Rainbow;
            scene.camera.automaticGain = true;
            scene.camera.temperatureRange = Float2(static_cast<Float>(-10), static_cast<Float>(40));
            scene.camera.device = DeviceModel{.pixels = static_cast<Float>(160), .noise = static_cast<Float>(80)};
            scene.camera.lens = LensModel{.fNumber = static_cast<Float>(1.4),
                                          .focusDistance = static_cast<Float>(3.5),
                                          .sensorWidth = static_cast<Float>(24),
                                          .blades = 7,
                                          .diffraction = false};
            scene.heat.air = static_cast<Float>(-5);
            scene.heat.sky = static_cast<Float>(-60);
            painted.beyondVisible.nearInfrared = static_cast<Float>(0.6);
            painted.beyondVisible.ultraviolet = static_cast<Float>(0.05);
            painted.heat.emissivity = static_cast<Float>(0.8);
            scene.objects[3].material.beyondVisible.spectrum = std::make_shared<const SpectrumTable>(
                SpectrumTable{{}, static_cast<Float>(700), static_cast<Float>(100), {Half<Float>(), One<Float>()}}
            );
            scene.objects[3].material.heat.refractionIndex = static_cast<Float>(4);
            scene.objects[4].temperature.celsius = static_cast<Float>(36.6);
            scene.objects[5].temperature.celsius = static_cast<Float>(30);
            scene.objects[5].temperature.pattern = noise;
            scene.objects[5].temperature.span = static_cast<Float>(-4);
            scene.objects[6].temperature.pattern = noise;
            scene.heat.wind = static_cast<Float>(3);
            scene.heat.whiteIlluminance = static_cast<Float>(800);
            scene.heat.unitsPerMeter = static_cast<Float>(100);
            scene.heat.dailyRange = static_cast<Float>(9);
            scene.heat.humidity = static_cast<Float>(70);
            scene.heat.pressure = static_cast<Float>(0.6);
            painted.heat.substance = Substance::StainlessSteel;
            painted.heat.thickness = static_cast<Float>(1.5);
            scene.objects[4].temperature.conductance = static_cast<Float>(5);
            painted.heat.temperature = TemperatureModel{static_cast<Float>(12), static_cast<Float>(2), noise};
            scene.objects[1].material.heat.efficacy = static_cast<Float>(15);
            for (auto& light : scene.lights)
            {
                light.temperature = static_cast<Float>(90);
                light.efficacy = static_cast<Float>(70);
            }
            for (auto& fog : scene.fogs)
            {
                fog.dropletSize = static_cast<Float>(3);
            }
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

        // A material's absorption and scattering as a colour and a distance, and in their deprecated form of lengths
        TEST_METHOD(acceptsAbsorptionAndScatteringInBothForms)
        {
            const auto schema = sceneSchema();
            for (
                const std::string_view text : {
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"color": {"srgb": "#80c0ff"}, "distance": 0.5}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"color": {"hsv": [200, 0.5, 1]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": 3}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": 10}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": [0.9, 0.35, 0.1]}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"color": {"linear-srgb": [1, 0.5, 0.25]}, "distance": 0.09}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"distance": 0}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": 0.25}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": [0.09, 0.045, 0.02]}}]})",
                })
            {
                const auto scene = readSceneJson(text);
                Assert::IsTrue(scene.has_value(), wide(std::string{text}).c_str(), LINE_INFO());
                const auto found = violations(schema, jsoncons::json::parse(text));
                Assert::IsTrue(found.empty(), wide(std::string{text} + "\n" + found).c_str(), LINE_INFO());
            }
        }

        // A colour as an environment light with portals, a sky's stars, one without air, a sun's disc, an ambient light
        // that follows the background
        TEST_METHOD(acceptsAColoursLightItsSunAndTheAmbientLightThatFollowsIt)
        {
            const auto schema = sceneSchema();
            for (
                const std::string_view text : {
                    R"({"background": {"color": {"srgb": "#8080ff"}, "environmentLight": true}})",
                    R"({"background": {"color": {"srgb": "#8080ff"}, "brightness": 2, "environmentLight": false}})",
                    R"({"background": {"color": {"srgb": "#8080ff"}, "environmentLight": true, "portals": [{"position": [0, 0, 0], "size": [1, 2]}]}})",
                    R"({"background": {"sky": {"stars": {}, "airglow": 20}}})",
                    R"({"background": {"sky": {"air": true, "clouds": [{}, {"kind": "cirrus", "windDirection": -20, "rain": 0.02}]}}})",
                    R"({"background": {"sky": {"air": true, "stars": {"seed": 3}}, "portals": []}})",
                    R"({"background": {"sky": {"air": false}}})",
                    R"({"background": {"sky": {"air": false, "stars": {"seed": 7, "brightness": 1e6, "galaxy": 0.25, "galaxyTilt": 90, "galaxyNode": 10, "galaxyCenter": -20}}, "environmentLight": true, "portals": []}})",
                    R"({"background": {"sky": {"sun": {"brightness": 0}, "suns": [], "bodies": [{}]}}})",
                    R"({"background": {"sky": {"sun": {"name": "A", "temperature": 5000, "radius": 6e5, "distance": 1.4e8, "period": 687, "start": 10, "eccentricity": 0.09, "nearest": 251}, "day": 600, "suns": [{"distance": 3e7, "period": 40, "inclination": 12, "node": 30, "start": -20}]}}})",
                    R"({"background": {"sky": {"bodies": [{"surface": "rock", "craters": 0.7, "plains": 0.1, "eccentricity": 0.5, "nearest": -30}, {"around": "sun", "surface": "gas", "bands": 0.8, "turbulence": 0.2, "rings": {"inner": 1.5, "outer": 2.5, "opacity": 0.4}}]}}})",
                    R"({"ambient": {"backgroundShare": 0.5}})",
                    R"({"lights": [{"type": "directional", "angularRadius": 1, "showsDisc": true}]})",
                })
            {
                const auto scene = readSceneJson(text);
                Assert::IsTrue(scene.has_value(), wide(std::string{text}).c_str(), LINE_INFO());
                const auto found = violations(schema, jsoncons::json::parse(text));
                Assert::IsTrue(found.empty(), wide(std::string{text} + "\n" + found).c_str(), LINE_INFO());
                // and what the writer makes of it
                const auto written = writeSceneJson(*scene);
                const auto foundWritten = violations(schema, jsoncons::json::parse(written));
                Assert::IsTrue(foundWritten.empty(), wide(written + "\n" + foundWritten).c_str(), LINE_INFO());
            }
        }

        // A texture channel's one channel of its image
        TEST_METHOD(acceptsATextureChannelsImageChannel)
        {
            const auto schema = sceneSchema();
            for (
                const std::string_view text : {
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": "red"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "linear": true, "channel": "green"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"specular": {"texture": "orm", "wrap": "clamp", "channel": "blue"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"texture": "orm", "channel": "color"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"product": [{"texture": "orm", "channel": "red"}, 0.5]}}}}]})",
                })
            {
                const auto scene = readSceneJson(text);
                Assert::IsTrue(scene.has_value(), wide(std::string{text}).c_str(), LINE_INFO());
                const auto found = violations(schema, jsoncons::json::parse(text));
                Assert::IsTrue(found.empty(), wide(std::string{text} + "\n" + found).c_str(), LINE_INFO());
                // and what the writer makes of it
                const auto written = writeSceneJson(*scene);
                const auto foundWritten = violations(schema, jsoncons::json::parse(written));
                Assert::IsTrue(foundWritten.empty(), wide(written + "\n" + foundWritten).c_str(), LINE_INFO());
            }
        }

        // Bumps from noise and channels in layers
        TEST_METHOD(acceptsBumpsSolidNoiseAndLayers)
        {
            const auto schema = sceneSchema();
            for (
                const std::string_view text : {
                    R"({"objects": [{"form": "sphere", "material": {"bumpHeight": -0.1}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"bumpHeight": 1, "channels": {"bump": {"texture": "marble"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"solidNoise": {}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"size": [1, 2, 3], "shape": "ridged", "octaves": 8, "detail": 1, "seed": 0, "tubeRadius": 0.2}}}}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {}}}}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {"wind": 0, "direction": -30, "fetch": 0.5, "time": -2, "seed": 0}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 0.5}]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 0.5}, {"channel": {"srgb": "#ffffff"}, "height": [null, 3], "heightBlend": 1, "slope": [10, 90], "slopeBlend": 5, "cover": 0.5, "patchSize": 2, "patchSoftness": 0, "seed": 3}]}}}}]})",
                })
            {
                const auto scene = readSceneJson(text);
                Assert::IsTrue(scene.has_value(), wide(std::string{text}).c_str(), LINE_INFO());
                const auto found = violations(schema, jsoncons::json::parse(text));
                Assert::IsTrue(found.empty(), wide(std::string{text} + "\n" + found).c_str(), LINE_INFO());
                const auto written = writeSceneJson(*scene);
                const auto foundWritten = violations(schema, jsoncons::json::parse(written));
                Assert::IsTrue(foundWritten.empty(), wide(written + "\n" + foundWritten).c_str(), LINE_INFO());
            }
        }

        // What the reader rejects (of valid JSON), the schema rejects too
        TEST_METHOD(rejectsWhatTheReaderRejects)
        {
            const auto schema = sceneSchema();
            for (
                const std::string_view text : {
                    R"({"name": 3})",
                    R"({"camera": {"fieldOfView": 180}})",
                    R"({"camera": {"target": [0, 0, 0]}})",
                    R"({"camera": {"sensor": "film"}})",
                    R"({"camera": {"lens": {"fNumber": 0}}})",
                    R"({"camera": {"lens": {"focusDistance": -1}}})",
                    R"({"camera": {"lens": {"blades": 2}}})",
                    R"({"camera": {"lens": {"blades": 5.5}}})",
                    R"({"camera": {"lens": {"aperture": 2}}})",
                    R"({"camera": {"lens": {"diffraction": 1}}})",
                    R"({"camera": {"palette": "grey"}})",
                    R"({"camera": {"temperatureRange": [20]}})",
                    R"({"camera": {"device": {}}})",
                    R"({"camera": {"sensor": "infrared", "device": {}}})",
                    R"({"camera": {"sensor": "thermal", "device": {"resolution": 50}}})",
                    R"({"camera": {"sensor": "intensifier-2", "device": {"pixels": 50}}})",
                    R"({"camera": {"sensor": "thermal", "device": {"pixels": 0}}})",
                    R"({"camera": {"sensor": "thermal", "device": {"noise": -1}}})",
                    R"({"camera": {"sensor": "intensifier-3", "device": {"gain": 5}}})",
                    R"({"camera": {"temperatureRange": [-300, 20]}})",
                    R"({"heat": {"air": -300}})",
                    R"({"heat": {"ground": 10}})",
                    R"({"lights": [{"type": "point", "temperature": 60}]})",
                    R"({"lights": [{"type": "directional", "temperature": 60}]})",
                    R"({"objects": [{"form": "sphere", "temperature": "hot"}]})",
                    R"({"objects": [{"form": "sphere", "temperature": {"value": 30, "span": 5}}]})",
                    R"({"objects": [{"form": "sphere", "temperature": {"conductance": 5}}]})",
                    R"({"heat": {"wind": -1}})",
                    R"({"heat": {"whiteIlluminance": -1}})",
                    R"({"heat": {"dailyRange": -1}})",
                    R"({"heat": {"humidity": 101}})",
                    R"({"heat": {"pressure": -1}})",
                    R"({"heat": {"unitsPerMeter": 0}})",
                    R"({"objects": [{"form": "sphere", "material": {"heat": {"substance": "cheese"}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"heat": {"thickness": -1}}}]})",
                    R"({"lights": [{"type": "sphere", "efficacy": 0}]})",
                    R"({"lights": [{"type": "directional", "efficacy": 90}]})",
                    R"({"fog": [{"dropletSize": 0}]})",
                    R"({"objects": [{"form": "sphere", "material": {"heat": {"emissivity": 1.1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"heat": {"refractionIndex": 0}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"size": 0}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"octaves": 9}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"detail": 2}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"tubeRadius": 0}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": {"height": 2}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"bumpHeight": "high"}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {"wind": -1}}}}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {"fetch": 0}}}}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {"seed": -1}}}}}]})",
                    R"({"objects": [{"form": "plane", "material": {"channels": {"bump": {"waves": {"height": 2}}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": []}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 1, "cover": 1}]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 1}, {"cover": 1}]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 1}, {"channel": 1, "slope": [0, 181]}]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [{"channel": 1}, {"channel": 1, "height": [1]}]}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"beyondVisible": {"nearInfrared": 2}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"beyondVisible": {"infrared": 1}}}]})",
                    R"({"background": {"color": {"srgb": "#ff8000"}, "environment": {"texture": "sky"}}})",
                    R"({"background": {"environment": {"projection": "mirror-ball"}}})",
                    R"({"background": {"color": {"srgb": "#ffffff"}, "portals": []}})",
                    R"({"background": {"sky": {}, "portals": [{"size": [1, 2]}]}})",
                    R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0]}]}})",
                    R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0], "size": [1, 0]}]}})",
                    R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0], "size": [1, 2, 3]}]}})",
                    R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0], "size": [1, 2], "normal": 1}]}})",
                    R"({"background": {"color": {"srgb": "#ffffff"}, "environmentLight": false, "portals": []}})",
                    R"({"background": {"color": {"srgb": "#ffffff"}, "environmentLight": 1}})",
                    R"({"background": {"sky": {}, "environmentLight": true}})",
                    R"({"background": {"sky": {"air": true}, "environmentLight": true}})",
                    R"({"background": {"sky": {"air": false}, "portals": []}})",
                    R"({"background": {"sky": {"air": false}, "environmentLight": false, "portals": []}})",
                    R"({"background": {"sky": {"stars": {"seed": -1}}}})",
                    R"({"background": {"sky": {"airglow": -1}}})",
                    R"({"background": {"sky": {"stars": {"galaxy": 1.5}}}})",
                    R"({"background": {"sky": {"stars": {"brightness": -1}}}})",
                    R"({"background": {"sky": {"stars": {"galaxyTilt": 181}}}})",
                    R"({"background": {"sky": {"stars": {"count": 9000}}}})",
                    R"({"background": {"sky": {"clouds": {}}}})",
                    R"({"background": {"sky": {"clouds": [{"kind": "nimbus"}]}}})",
                    R"({"background": {"sky": {"clouds": [{"cover": 1.5}]}}})",
                    R"({"background": {"sky": {"clouds": [{"size": 0}]}}})",
                    R"({"background": {"sky": {"clouds": [{"windSpeed": -1}]}}})",
                    R"({"background": {"sky": {"air": false, "clouds": []}}})",
                    R"({"background": {"sky": {"sun": {"temperature": 0}}}})",
                    R"({"background": {"sky": {"sun": {"inclination": 40}}}})",
                    R"({"background": {"sky": {"day": 0.5}}})",
                    R"({"background": {"sky": {"suns": [{"distance": 3e7}]}}})",
                    R"({"background": {"sky": {"bodies": [{"inclination": 181}]}}})",
                    R"({"background": {"sky": {"bodies": [{"eccentricity": 1}]}}})",
                    R"({"background": {"sky": {"sun": {"eccentricity": 1}}}})",
                    R"({"background": {"sky": {"bodies": [{"bands": 0.5}]}}})",
                    R"({"background": {"sky": {"bodies": [{"surface": "gas", "craters": 0.5}]}}})",
                    R"({"background": {"sky": {"bodies": [{"rings": {"opacity": 2}}]}}})",
                    R"({"ambient": {"brightness": -1}})",
                    R"({"ambient": {"backgroundShare": -1}})",
                    R"({"ambient": {"backgroundShare": 1, "brightness": 1}})",
                    R"({"ambient": {"backgroundShare": 1, "color": {"srgb": "#ffffff"}}})",
                    R"({"fog": {}})",
                    R"({"fog": [{"density": 1}]})",
                    R"({"fog": [{"distance": 0}]})",
                    R"({"fog": [{"anisotropy": 1}]})",
                    R"({"fog": [{"shape": "cone"}]})",
                    R"({"fog": [{"position": [0, 0, 0]}]})",
                    R"({"fog": [{"shape": "everywhere", "softness": 1}]})",
                    R"({"fog": [{"shape": "box", "size": [1, 0, 1]}]})",
                    R"({"fog": [{"shape": "box", "softness": 2}]})",
                    R"({"fog": [{"shape": "form"}]})",
                    R"({"fog": [{"shape": "form", "form": "disc"}]})",
                    R"({"fog": [{"shape": "form", "form": {"type": "disc"}}]})",
                    R"({"fog": [{"shape": "form", "form": "torus", "scale": 0}]})",
                    R"({"fog": [{"shape": "form", "form": "torus", "size": 1}]})",
                    R"({"fog": [{"shape": "form", "form": "torus", "softness": 2}]})",
                    R"({"fog": [{"shape": "box", "form": "torus"}]})",
                    R"({"fog": [{"scale": 2}]})",
                    R"({"fog": [{"falloffHeight": -1}]})",
                    R"({"fog": [{"wisps": 1.5}]})",
                    R"({"fog": [{"wispSize": 0}]})",
                    R"({"fog": [{"wispSeed": -1}]})",
                    R"({"lights": [{"type": "lamp"}]})",
                    R"({"lights": [{"position": [0, 0, 0]}]})",
                    R"({"lights": [{"type": "point", "radius": 1}]})",
                    R"({"lights": [{"type": "box", "faces": ["+w"]}]})",
                    R"({"objects": [{"form": {"type": "landscape", "size": 0}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "height": -1}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "featureSize": 0}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "roughness": 2}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "steepest": 91}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "resolution": 5000}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "seed": 0.5}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "clearings": [{}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "clearings": [{"shape": "disc", "size": 1}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "clearings": [{"shape": "outline"}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "clearings": [{"shape": "objects"}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "clearings": [{"shape": "rectangle", "blend": -1}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "cuts": [{}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "cuts": [{"form": "plane"}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "cuts": [{"form": "box", "margin": 1}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "cuts": [{"objects": ["house"], "margin": -1}]}}]})",
                    R"({"objects": [{"form": {"type": "landscape", "cuts": [{"objects": ["house"], "form": "box"}]}}]})",
                    R"({"objects": [{"form": {"type": "tree", "height": 0}}]})",
                    R"({"objects": [{"form": {"type": "tree", "stems": 0}}]})",
                    R"({"objects": [{"form": {"type": "tree", "forks": 25}}]})",
                    R"({"objects": [{"form": {"type": "tree", "crown": "round"}}]})",
                    R"({"objects": [{"form": {"type": "tree", "branches": [{"bare": 2}]}}]})",
                    R"({"objects": [{"form": {"type": "tree", "branches": [{"arrangement": "whorled"}]}}]})",
                    R"({"objects": [{"form": {"type": "tree", "branches": 3}}]})",
                    R"({"objects": [{"form": {"type": "tree", "leaves": {"shape": "heart"}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "leaves": {"size": 0}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "detail": 513}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"shade": 2}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"yearsToRot": 0}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"drought": 1.1}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"mossYears": -1}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"fungi": -1}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"rot": 1}}}]})",
                    R"({"objects": [{"form": {"type": "tree", "condition": {"storm": {"speed": -1}}}}]})",
                    R"({"objects": [{"form": "tree", "storm": {}}]})",
                    R"({"objects": [{"form": "landscape", "storm": {"yearsAgo": -1}}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "box", "dead": 0.1}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "tree", "dead": 2}]}]})",
                    R"({"objects": [{"form": "box", "plants": []}]})",
                    R"({"objects": [{"form": {"type": "box"}, "plants": []}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "plane"}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": {"type": "landscape"}}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "box", "variants": 2}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "tree", "variants": 0}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "tree", "size": 0}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "tree", "height": 2}]}]})",
                    R"({"objects": [{"form": "landscape", "plants": [{"form": "tree", "slope": [0, 91]}]}]})",
                    R"({"objects": [{"form": "box", "placement": {"anchor": "top"}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "box"}, {"form": "tree"}]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "box"}, {"form": "box", "placement": {"anchor": "ground"}}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": {"type": "tree"}}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "box", "placement": {"anchor": "ground"}}]}}]})",
                    R"({"fog": [{"shape": "form", "form": "tree"}]})",
                    R"({"objects": [{"form": {"type": "tube-path", "points": [[0, 0, 0]]}}]})",
                    R"({"objects": [{"form": {"type": "tube-path", "points": [[0, 0, 0], [1, 2]]}}]})",
                    R"({"objects": [{"form": {"type": "tube-path", "tubeRadius": 0}}]})",
                    R"({"objects": [{"form": {"type": "tube-path", "profile": [[0, 0], [1, 1]]}}]})",
                    R"({"lights": [{"type": "box", "texture": {"image": "test_card"}}]})",
                    R"({"lights": [{"type": "box", "texture": {"mode": "filter"}}]})",
                    R"({"lights": [{"type": "box", "texture": {"faces": {"+w": "test_card"}}}]})",
                    R"({"lights": [{"type": "box", "texture": {"faces": {"+x": 3}}}]})",
                    R"({"lights": [{"type": "disc", "texture": {"faces": {"+y": "test_card"}}}]})",
                    R"({"lights": [{"type": "disc", "texture": {"image": "test_card", "mode": "screen"}}]})",
                    R"({"lights": [{"type": "disc", "texture": "test_card"}]})",
                    R"({"lights": [{"type": "disc", "honeycomb": 90}]})",
                    R"({"lights": [{"type": "box", "honeycomb": 0}]})",
                    R"({"lights": [{"type": "tube", "honeycomb": 90}]})",
                    R"({"lights": [{"type": "form", "form": "torus", "honeycomb": 30}]})",
                    R"({"lights": [{"type": "form", "form": "torus", "texture": {"faces": {"+y": "test_card"}}}]})",
                    R"({"lights": [{"type": "tube", "texture": {"image": "test_card", "rotation": "90"}}]})",
                    R"({"lights": [{"type": "point", "texture": {"image": "test_card"}}]})",
                    R"({"lights": [{"type": "sphere", "honeycomb": 30}]})",
                    R"({"lights": [{"type": "disc", "falloff": -1}]})",
                    R"({"lights": [{"type": "sphere", "falloff": 1}]})",
                    R"({"lights": [{"type": "point", "color": {"rgb": [1, 1, 1]}}]})",
                    R"({"lights": [{"type": "point", "color": {"srgb": "#ff80"}}]})",
                    R"({"lights": [{"type": "point", "color": {"illuminant": "F2"}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": ""}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": [1, 2]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"step": 5, "values": [1]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": []}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": [-1]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 0, "values": [1]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": [1], "end": 1}}}]})",
                    R"({"lights": [{"type": "point", "color": {"emission": ""}}]})",
                    R"({"lights": [{"type": "point", "color": {"emission": {"start": 400, "values": [1, 2]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"bands": [{"peak": 450, "width": 1}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"bands": [{"peak": 450}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"emission": {"bands": [{"width": 20}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"bands": [{"peak": 450, "width": 20, "height": -1}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"edges": [{"width": 10}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"edges": [{"wavelength": 500, "width": 10, "below": -1}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"edges": [{"wavelength": 500, "width": -1}]}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"bands": [], "start": 400}}}]})",
                    R"({"lights": [{"type": "point", "color": {"spectrum": {"edges": {}}}}]})",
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
                    R"({"lights": [{"type": "form", "form": {"type": "plane"}}]})",
                    R"({"lights": [{"type": "form", "form": {"type": "csg", "operation": "xor"}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operation": "xor"}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": ["sphere", "box"]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "disc"}]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"placement": {}}]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "box", "scale": 1}]}}]})",
                    R"({"objects": [{"form": {"type": "csg", "tubeRadius": 0.1}}]})",
                    R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "box", "count": [2, 1, 1]}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "operands": []}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "plane"}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": {"type": "disc"}}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "count": [2, 0, 1]}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "count": [2, 1]}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "count": [1.5, 1, 1]}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "spacing": 1}]}}]})",
                    R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"placement": {}}]}}]})",
                    R"({"lights": [{"type": "form", "form": "mesh"}]})",
                    R"({"lights": [{"type": "form", "form": {"type": "torus", "tubeRadius": 0.6}}]})",
                    R"({"lights": [{"type": "form", "form": "torus", "scale": 0}]})",
                    R"({"lights": [{"type": "form", "form": "torus", "scale": [1, -1, 1]}]})",
                    R"({"lights": [{"type": "form", "form": "torus", "radius": 1}]})",
                    R"({"lights": [{"type": "point", "form": "torus"}]})",
                    R"({"lights": [{"type": "photometric", "profile": 3}]})",
                    R"({"lights": [{"type": "photometric", "radius": 1}]})",
                    R"({"lights": [{"type": "photometric", "opening": "profile"}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"size": 1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "disc"}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "size": [1, 0]}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "ellipse", "size": -1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "height": -1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "ellipsoid", "height": 0}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "glow": -1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "height": 1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "ellipse", "size": [1, 1, 1]}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "scale": 0}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "size": 1}}]})",
                    R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "scale": 2}}]})",
                    R"({"lights": [{"type": "point", "opening": {"shape": "profile"}}]})",
                    R"({"lights": [{"type": "point", "anchor": [0, 1, 0]}]})",
                    R"({"lights": [{"type": "directional", "anchor": [0, 1]}]})",
                    R"({"lights": [{"type": "directional", "showsDisc": 1}]})",
                    R"({"lights": [{"type": "point", "showsDisc": true}]})",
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
                    R"({"objects": [{"form": {"type": "lathe", "profile": [[0, 1]]}}]})",
                    R"({"objects": [{"form": {"type": "lathe", "profile": [[0, 1], [-1, 0]]}}]})",
                    R"({"objects": [{"form": {"type": "lathe", "profile": [[0, 1], [1, 0, 2]]}}]})",
                    R"({"objects": [{"form": {"type": "lathe", "smoothing": 181}}]})",
                    R"({"objects": [{"form": "sphere", "placement": {"translation": [1, 2]}}]})",
                    R"({"objects": [{"form": "box", "placement": {"scale": [1, 0, 1]}}]})",
                    R"({"objects": [{"form": "box", "placement": {"scale": 0}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "glass"}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffuse": 1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"noise": "perlin", "octaves": 9}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"noise": "perlin", "seed": 2000000000}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": "noise"}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": "alpha"}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": 1}}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"noise": "perlin", "channel": "red"}}}}]})",
                    R"({"objects": [{"form": "disc", "material": {"type": "translucent", "translucency": 1.5}}]})",
                    R"({"objects": [{"form": "disc", "material": {"type": "translucent", "translucency": "half"}}]})",
                    R"({"objects": [{"form": "disc", "material": {"type": "translucent", "sheen": 1.5}}]})",
                    R"({"objects": [{"form": "disc", "material": {"type": "translucent", "transmitted": 7}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "plastic", "metalness": -0.5}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "plastic", "metalness": "half"}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "method": "walk"}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "anisotropy": 1.5}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "anisotropy": -1.05}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "cloudiness": -0.1}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "cloudiness": 2}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"translucence": 1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "film": {"thickness": -1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "film": {"ior": 0}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "film": 300}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": 0}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": -1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"length": 1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"color": 1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": "clear"}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": [1, 2]}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"distance": -0.1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"tint": 1}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"color": "red"}}}]})",
                    R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": [1, 2, 3, 4]}}]})",
                })
            {
                Assert::IsFalse(readSceneJson(text).has_value(), wide(text).c_str(), LINE_INFO());
                Assert::IsFalse(violations(schema, jsoncons::json::parse(text)).empty(), wide(text).c_str(),
                                LINE_INFO());
            }
        }
    };
}
