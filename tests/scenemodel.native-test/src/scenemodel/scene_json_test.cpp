#include "scenemodel_tests.h"

#include "changed_forms.h"

#include <filesystem>
#include <format>
#include <string>

namespace scenemodel::test
{
    namespace
    {
        std::wstring wide(const std::string& text)
        {
            return {text.begin(), text.end()};
        }

        SceneModel readOk(const std::string_view text)
        {
            auto scene = readSceneJson(text);
            if (!scene)
            {
                Assert::Fail(wide(scene.error()).c_str(), LINE_INFO());
            }
            return *scene;
        }

        void assertError(const std::string_view text, const std::string& expected)
        {
            const auto scene = readSceneJson(text);
            Assert::IsFalse(scene.has_value(), L"an error", LINE_INFO());
            Assert::IsTrue(scene.error().find(expected) != std::string::npos, wide(scene.error()).c_str(), LINE_INFO());
        }

        // A scene with one of each kind of thing, away from the defaults
        SceneModel richScene()
        {
            SceneModel scene;
            scene.name = "rich \"scene\"";
            scene.description = "every kind of thing";
            scene.camera = {
                Float3(One<Float>(), OneHalf<Float>(), static_cast<Float>(4)),
                Float3(Zero<Float>(), Half<Float>(), Zero<Float>()), static_cast<Float>(35),
                Sensor::GalliumArsenideIntensifier, raytracer::color::Palette::Rainbow, true
            };
            scene.background.kind = BackgroundKind::Environment;
            scene.background.texture = "sky";
            scene.background.projection = raytracer::EnvironmentProjection::AllSkyFisheye;
            scene.background.horizonRadius = static_cast<Float>(0.43);
            scene.background.rotation = Float3(static_cast<Float>(-5), static_cast<Float>(120), Zero<Float>());
            scene.background.brightness = static_cast<Float>(2.5);
            PortalModel window;
            window.name = "window";
            window.position = Float3(static_cast<Float>(-4), static_cast<Float>(1.7), Half<Float>());
            window.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            window.size = Float2(static_cast<Float>(8.2), static_cast<Float>(3.4));
            scene.background.portals.push_back(window);
            PortalModel door;
            door.position = Float3(One<Float>(), One<Float>(), static_cast<Float>(-3));
            door.size = Float2(static_cast<Float>(0.9), Two<Float>());
            scene.background.portals.push_back(door);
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

            LightModel box;
            box.name = "softbox";
            box.description = "a note";
            box.type = LightType::Box;
            box.position = Float3(static_cast<Float>(1.8), static_cast<Float>(2.2), Two<Float>());
            box.size = Float3(static_cast<Float>(2.4), static_cast<Float>(0.04), static_cast<Float>(1.6));
            box.rotation = Float3(static_cast<Float>(49.2), static_cast<Float>(33.7), Zero<Float>());
            box.emittingFaces = LightModel::faceBit(1, false) | LightModel::faceBit(0, true);
            box.color = {
                ColorSpace::SRGB, Float3(One<Float>(), static_cast<Float>(128.0 / 255.0), Zero<Float>())
            };
            box.brightness = static_cast<Float>(0.6528131);
            box.gel = Color::linearSRGB(static_cast<Float>(0.2), Half<Float>(), One<Float>());
            scene.lights.push_back(box);
            LightModel sun;
            sun.type = LightType::Directional;
            sun.direction = Float3(static_cast<Float>(-2.5), static_cast<Float>(3), static_cast<Float>(3));
            sun.angularRadius = static_cast<Float>(0.27);
            sun.showsDisc = true;
            sun.color = Color::illuminant(ColorSpace::D65);
            sun.gel = Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.8), static_cast<Float>(0.6));
            sun.brightness = static_cast<Float>(0.45);
            sun.anchor = Float3(One<Float>(), Two<Float>(), -Half<Float>());
            scene.lights.push_back(sun);
            LightModel sphere;
            sphere.name = "sphere";
            sphere.type = LightType::Sphere;
            sphere.radius = static_cast<Float>(0.12);
            sphere.color = {ColorSpace::XyY, Float3(static_cast<Float>(0.4), static_cast<Float>(0.4), One<Float>())};
            sphere.gel = Color{ColorSpace::HSV, Float3(static_cast<Float>(200), Half<Float>(), One<Float>())};
            scene.lights.push_back(sphere);
            LightModel point;
            point.name = "point";
            point.color = {ColorSpace::HSV, Float3(static_cast<Float>(30), Half<Float>(), One<Float>())};
            scene.lights.push_back(point);
            LightModel spot;
            spot.name = "spot";
            spot.type = LightType::Spot;
            spot.position = Float3(Half<Float>(), static_cast<Float>(2.5), One<Float>());
            spot.target = Float3(Zero<Float>(), Zero<Float>(), -Half<Float>());
            spot.roll = static_cast<Float>(15);
            // a rectangle's radius and a disc's size aren't written: they read back as SpotModel's defaults
            spot.spot.emitter = {
                SpotOutlineShape::Rectangle, static_cast<Float>(0.02),
                Float2(static_cast<Float>(0.1), static_cast<Float>(0.05))
            };
            spot.spot.shutter = {SpotOutlineShape::Disc, static_cast<Float>(0.08), Float2(static_cast<Float>(0.2))};
            spot.spot.length = static_cast<Float>(0.3);
            spot.spot.filter = SpotFilter::Honeycomb;
            spot.spot.cutoffAngle = static_cast<Float>(25);
            spot.spot.housing = true;
            spot.spot.barnDoors =
                SpotBarnDoorsModel{Float2(static_cast<Float>(0.3), static_cast<Float>(0.15)), static_cast<Float>(0.12)};
            spot.spot.tilt = Float2(static_cast<Float>(12.5), static_cast<Float>(-7));
            scene.lights.push_back(spot);
            LightModel profile = spot;
            profile.name = "profile";
            profile.spot.focus = static_cast<Float>(4.5);
            profile.spot.tilt = {};
            profile.spot.barnDoors.reset();
            profile.gel =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.3), static_cast<Float>(0.1));
            profile.spot.gobo = SpotGoboModel{"window", GoboPlane::Shutter, static_cast<Float>(12)};
            profile.spot.reflector =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.9), static_cast<Float>(0.85));
            LightModel disc;
            disc.name = "disc";
            disc.type = LightType::Disc;
            disc.position = Float3(Zero<Float>(), OneHalf<Float>(), Zero<Float>());
            disc.rotation = Float3(static_cast<Float>(180), Zero<Float>(), Zero<Float>());
            disc.radius = static_cast<Float>(0.3);
            disc.twoSided = true;
            scene.lights.push_back(disc);
            LightModel tube;
            tube.name = "tube";
            tube.type = LightType::Tube;
            tube.position = Float3(Half<Float>(), One<Float>(), static_cast<Float>(-0.2));
            tube.rotation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(90));
            tube.radius = static_cast<Float>(0.02);
            tube.length = static_cast<Float>(1.2);
            tube.color = Color::ofLamp(raytracer::spectral::Lamp::Neon);
            scene.lights.push_back(tube);
            LightModel ring;
            ring.name = "ring";
            ring.type = LightType::Form;
            ring.position = Float3(Half<Float>(), One<Float>(), static_cast<Float>(-0.2));
            ring.rotation = Float3(static_cast<Float>(90), Zero<Float>(), static_cast<Float>(15));
            ring.form = FormModel::of(FormKind::CappedTorus);
            ring.form.angle = static_cast<Float>(300);
            ring.scale = Float3(Half<Float>(), Half<Float>(), static_cast<Float>(0.25));
            ring.color = Color::narrowBand(static_cast<Float>(465), static_cast<Float>(22.5));
            scene.lights.push_back(ring);
            LightModel photometric;
            photometric.name = "photometric";
            photometric.type = LightType::Photometric;
            photometric.position = Float3(Zero<Float>(), Two<Float>(), One<Float>());
            photometric.target = Float3(Zero<Float>(), Zero<Float>(), NegativeOne<Float>());
            photometric.roll = static_cast<Float>(30);
            photometric.profile = "batwing";
            scene.lights.push_back(photometric);
            photometric.name = "panel";
            // the file's opening in centimetres (its size is the scene's own opening's, which a file doesn't keep)
            photometric.opening.kind = PhotometricOpeningKind::Profile;
            photometric.opening.scale = static_cast<Float>(100);
            scene.lights.push_back(photometric);
            photometric.name = "oval";
            photometric.opening = {
                PhotometricOpeningKind::Ellipse, One<Float>(),
                Float2(static_cast<Float>(0.4), static_cast<Float>(0.25))
            };
            scene.lights.push_back(photometric);
            scene.lights.push_back(profile);
            LightModel honeycomb;
            honeycomb.type = LightType::Spot;
            honeycomb.spot.filter = SpotFilter::Honeycomb;
            scene.lights.push_back(honeycomb);

            ObjectModel teapot;
            teapot.name = "teapot";
            teapot.form.kind = FormKind::Mesh;
            teapot.form.boxMapping = raytracer::BoxTextureMapping::PerFace;
            teapot.form.mesh = "teapot";
            teapot.form.fit = static_cast<Float>(0.6);
            teapot.placement = {
                One<Float3>(), Float3(Zero<Float>(), static_cast<Float>(-30), Zero<Float>()),
                Float3(static_cast<Float>(0.96), static_cast<Float>(-0.28), static_cast<Float>(-1.2)), Anchor::Bottom
            };
            teapot.material.type = MaterialType::Dielectric;
            teapot.material.ior = OneHalf<Float>();
            teapot.material.roughness = static_cast<Float>(0.05);
            teapot.material.absorptionColor =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.35), static_cast<Float>(0.1));
            teapot.material.absorptionDistance = Half<Float>();
            // (materials by name, as an OBJ file's are replaced)
            MaterialModel brass;
            brass.type = MaterialType::Metal;
            brass.color = Color::linearSRGB(One<Float>(), static_cast<Float>(0.75), static_cast<Float>(0.25));
            teapot.meshMaterials.push_back({"lid", brass});
            teapot.meshMaterials.push_back({"dark wood", MaterialModel{}});
            scene.objects.push_back(teapot);

            ObjectModel box2;
            box2.name = "noisy box";
            box2.form.kind = FormKind::Box;
            box2.form.boxMapping = raytracer::BoxTextureMapping::Spherical;
            box2.form.mesh = "";
            box2.form.fit = Zero<Float>();
            box2.placement.scale = Float3(static_cast<Float>(0.35), static_cast<Float>(0.6), static_cast<Float>(0.35));
            box2.material.type = MaterialType::Plastic;
            box2.material.color = {
                ColorSpace::XYZ, Float3(static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(0.4))
            };
            box2.material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product(
                {ChannelModel::image("marble"),
                 ChannelModel::constant(
                     Color::linearSRGB(static_cast<Float>(0.4), static_cast<Float>(0.6), One<Float>())
                 )}
            );
            auto noise = ChannelModel::noiseOf(NoiseKind::Simplex, 8);
            noise.seed = 7;
            box2.material.channelOverride(MaterialChannel::Roughness) = noise;
            auto earth = ChannelModel::image("earth");
            earth.linear = true;
            earth.wrap = raytracer::TextureWrap::ClampV;
            earth.imageChannel = raytracer::ImageChannel::Blue;
            box2.material.channelOverride(MaterialChannel::Specular) = earth;
            box2.material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            box2.textureTransform = {
                Float2(Half<Float>(), Two<Float>()), static_cast<Float>(30),
                Float2(static_cast<Float>(0.1), static_cast<Float>(0.2))
            };
            scene.objects.push_back(box2);

            ObjectModel floor;
            floor.form.kind = FormKind::Plane;
            floor.material.type = MaterialType::Emissive;
            floor.material.color = Color::grey(Zero<Float>());
            scene.objects.push_back(floor);

            ObjectModel leaf;
            leaf.name = "leaf";
            leaf.form.kind = FormKind::Disc;
            leaf.material.type = MaterialType::Translucent;
            leaf.material.color = Color::linearSRGB(static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(0.1));
            leaf.material.translucency = static_cast<Float>(0.7);
            leaf.material.channelOverride(MaterialChannel::Translucency) = ChannelModel::image("checker");
            scene.objects.push_back(leaf);

            ObjectModel jade;
            jade.name = "jade";
            jade.form.kind = FormKind::Sphere;
            jade.material.type = MaterialType::Subsurface;
            jade.material.scatteringDistance = static_cast<Float>(0.3);
            jade.material.scatteringTint = Color{ColorSpace::SRGB, Float3(One<Float>(), Half<Float>(), Zero<Float>())};
            jade.material.subsurfaceMethod = ScatteringMethod::RandomWalk;
            jade.material.anisotropy = static_cast<Float>(-0.35);
            scene.objects.push_back(jade);

            ObjectModel milkGlass;
            milkGlass.name = "milk glass";
            milkGlass.form.kind = FormKind::Sphere;
            milkGlass.material.type = MaterialType::Dielectric;
            milkGlass.material.ior = OneHalf<Float>();
            milkGlass.material.color = Color::grey(static_cast<Float>(0.9));
            milkGlass.material.cloudiness = static_cast<Float>(0.6);
            milkGlass.material.scatteringDistance = static_cast<Float>(0.05);
            milkGlass.material.subsurfaceMethod = ScatteringMethod::RandomWalk;
            milkGlass.material.anisotropy = static_cast<Float>(0.8);
            scene.objects.push_back(milkGlass);

            ObjectModel paintedMetal;
            paintedMetal.name = "painted metal";
            paintedMetal.form.kind = FormKind::Sphere;
            paintedMetal.material.type = MaterialType::Plastic;
            paintedMetal.material.metalness = static_cast<Float>(0.35);
            auto metalness = ChannelModel::image("orm.png");
            metalness.linear = true;
            metalness.imageChannel = raytracer::ImageChannel::Blue;
            paintedMetal.material.channelOverride(MaterialChannel::Metalness) = metalness;
            scene.objects.push_back(paintedMetal);
            return scene;
        }
    }

    TEST_CLASS (SceneJsonTest)
    {
        public
        :
        TEST_METHOD(readsAMinimalScene)
        {
            const auto scene = readOk(R"({
                // comments and trailing commas are fine
                "name": "minimal",
                "lights": [{"type": "point", "position": [0, 1, 2]},],
                "objects": [{"form": "sphere"}]
            })");
            Assert::AreEqual(std::string{"minimal"}, scene.name, L"name", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.lights.size(), L"lights", LINE_INFO());
            Assert::AreEqual(Two<Float>(), scene.lights[0].position[2], L"position", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.objects.size(), L"objects", LINE_INFO());
            Assert::IsTrue(scene.objects[0].material == MaterialModel{}, L"the default material", LINE_INFO());
        }

        TEST_METHOD(readsColoursInEverySpace)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "point", "color": {"srgb": "#ff8000"}},
                {"type": "point", "color": {"srgb": [1, 0.5, 0]}},
                {"type": "point", "color": {"linear-srgb": [1, 2, 3]}},
                {"type": "point", "color": {"xyz": [0.9, 1, 1.1]}},
                {"type": "point", "color": {"xyY": [0.3, 0.3, 1]}},
                {"type": "point", "color": {"hsv": [120, 1, 1]}},
                {"type": "point", "color": {"blackbody": 3200}},
                {"type": "point", "color": {"illuminant": "A"}},
                {"type": "point", "color": {"lamp": "FL3.15"}},
                {"type": "point", "color": {"band": {"peak": 532}}},
                {"type": "point", "color": {"band": {"peak": 590, "width": 15}}, "gel": {"srgb": "#ff8000"}}
            ]})");
            const auto& lights = scene.lights;
            Assert::IsTrue(lights[0].color.space == ColorSpace::SRGB, L"hex", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(128.0 / 255.0), lights[0].color.values[1], static_cast<Float>(1e-6), L"hex value",
                LINE_INFO()
            );
            Assert::IsTrue(lights[2].color.space == ColorSpace::LinearSRGB, L"linear", LINE_INFO());
            Assert::IsTrue(lights[3].color.space == ColorSpace::XYZ, L"xyz", LINE_INFO());
            Assert::IsTrue(lights[4].color.space == ColorSpace::XyY, L"xyY", LINE_INFO());
            Assert::IsTrue(lights[5].color.space == ColorSpace::HSV, L"hsv", LINE_INFO());
            Assert::IsTrue(lights[6].color == Color::blackbody(static_cast<Float>(3200)), L"blackbody", LINE_INFO());
            Assert::IsTrue(lights[7].color.space == ColorSpace::IlluminantA, L"illuminant", LINE_INFO());
            Assert::IsTrue(lights[8].color == Color::ofLamp(raytracer::spectral::Lamp::FL3_15), L"lamp", LINE_INFO());
            Assert::IsTrue(lights[9].color == Color::narrowBand(static_cast<Float>(532), Zero<Float>()), L"line",
                           LINE_INFO());
            Assert::IsTrue(
                lights[10].color == Color::narrowBand(static_cast<Float>(590), static_cast<Float>(15)), L"band",
                LINE_INFO()
            );
            Assert::IsTrue(lights[10].gel.has_value() && lights[10].gel->space == ColorSpace::SRGB, L"a point's gel",
                           LINE_INFO());
            Assert::IsFalse(lights[9].gel.has_value(), L"no gel", LINE_INFO());
        }

        TEST_METHOD(reportsErrorsWithTheirPlace)
        {
            assertError("{", "not valid JSON");
            assertError(R"({"lights": [{"type": "point"}, {"type": "lamp"}]})", "lights[1].type: unknown value 'lamp'");
            assertError(R"({"objects": [{"form": "sphere", "colour": 1}]})", "objects[0]: unknown key 'colour'");
            assertError(R"({"objects": [{"name": "x"}]})", "objects[0]: missing key 'form'");
            assertError(R"({"lights": [{"type": "point", "color": {"rgb": [1, 1, 1]}}]})",
                        "lights[0].color.rgb: unknown colour space");
            assertError(R"({"lights": [{"type": "point", "color": {"lamp": "argon"}}]})",
                        "lights[0].color.lamp: unknown value 'argon'");
            assertError(R"({"lights": [{"type": "point", "color": {"band": {"width": 2}}}]})",
                        "lights[0].color.band: missing key 'peak'");
            assertError(R"({"lights": [{"type": "point", "color": {"band": {"peak": 500, "width": -1}}}]})",
                        "lights[0].color.band.width: expected a number of at least 0");
            assertError(R"({"lights": [{"type": "point", "radius": 1}]})", "unknown key 'radius'");
            assertError(R"({"lights": [{"type": "form"}]})", "lights[0]: missing key 'form'");
            assertError(
                R"({"lights": [{"type": "form", "form": "plane"}]})", "lights[0].form: a plane can't be a light"
            );
            assertError(R"({"lights": [{"type": "form", "form": "torus", "scale": [1, -1, 1]}]})",
                        "lights[0].scale: expected");
            assertError(R"({"objects": [{"form": "sphere", "placement": {"translation": [1, 2]}}]})",
                        "objects[0].placement.translation: expected an array of 3 numbers");
            assertError(R"({"objects": [{"form": {"type": "mesh"}}]})", "missing key 'name'");
            assertError(R"({"objects": [{"form": {"type": "torus", "radius": 1}}]})",
                        "objects[0].form: unknown key 'radius'");
            assertError(R"({"objects": [{"form": {"type": "torus", "tubeRadius": 0.6}}]})",
                        "objects[0].form.tubeRadius: expected a number above 0 and at most 0.5");
            assertError(R"({"objects": [{"form": {"type": "round-box", "size": [1, 0, 1]}}]})",
                        "objects[0].form.size: expected sides above 0");
            for (const auto& [parameters, error] : {
                     std::pair{R"("size": 0)", "size: expected sides above 0"},
                     std::pair{R"("height": -1)", "height: expected a number of at least 0"},
                     std::pair{R"("roughness": 2)", "roughness: expected a number from 0 to 1"},
                     std::pair{R"("steepest": 91)", "steepest: expected a number from 0 to 90"},
                     std::pair{R"("resolution": 5000)", "resolution: expected a whole number from 1 to 4096"},
                     std::pair{R"("snow": 1)", "unknown key 'snow'"},
                     std::pair{R"("clearings": [{"radius": 1}])", "clearings[0]: missing key 'shape'"},
                     std::pair{R"("clearings": [{"shape": "disc", "size": 1}])", "clearings[0]: unknown key 'size'"},
                     std::pair{R"("clearings": [{"shape": "outline"}])", "clearings[0]: missing key 'points'"},
                     std::pair{R"("clearings": [{"shape": "outline", "points": [[0, 0], [1, 0]]}])",
                               "clearings[0].points: expected 3 points"},
                     std::pair{R"("clearings": [{"shape": "objects"}])", "clearings[0]: missing key 'objects'"},
                     std::pair{R"("clearings": [{"shape": "rectangle", "blend": -1}])",
                               "clearings[0].blend: expected a number of at least 0"},
                     std::pair{R"("cuts": [{}])", "cuts[0]: missing key 'form'"},
                     std::pair{R"("cuts": [{"form": "plane"}])", "cuts[0].form: a layer's operand is a finite solid"},
                     std::pair{R"("cuts": [{"form": "box", "margin": 1}])", "cuts[0]: unknown key 'margin'"},
                     std::pair{R"("cuts": [{"objects": ["house"], "margin": -1}])",
                               "cuts[0].margin: expected a number of at least 0"},
                     std::pair{R"("cuts": [{"objects": ["house"], "form": "box"}])", "cuts[0]: unknown key 'form'"},
                     std::pair{R"("cuts": [{"form": "box", "count": [1048576, 2, 1]}])",
                               "a landscape has at most 1048576 cuts"}
                 })
            {
                assertError(
                    std::string{R"({"objects": [{"form": {"type": "landscape", )"} + parameters + "}}]}", error
                );
            }
            for (const auto& [parameters, error] : {
                     std::pair{R"("height": 0)", "height: expected a number above 0"},
                     std::pair{R"("stems": 0)", "stems: expected a whole number from 1"},
                     std::pair{R"("forks": 25)", "forks: expected a whole number from 0 to 24"},
                     std::pair{R"("bend": 1.5)", "bend: expected a number from -1 to 1"},
                     std::pair{R"("crown": "round")", "crown: unknown value 'round'"},
                     std::pair{R"("species": "oak")", "unknown key 'species'"},
                     std::pair{R"("branches": [{}, {"bare": 2}])", "branches[1].bare: expected a number from 0 to 1"},
                     std::pair{R"("branches": [{"arrangement": "whorled"}])", "branches[0].arrangement: unknown value"},
                     std::pair{R"("leaves": {"shape": "heart"})", "leaves.shape: unknown value 'heart'"},
                     std::pair{R"("leaves": {"size": 0})", "leaves.size: expected a number above 0"},
                     std::pair{R"("detail": 513)", "detail: expected a whole number from 1 to 512"},
                     std::pair{R"("condition": {"shade": 2})", "condition.shade: expected a number from 0 to 1"},
                     std::pair{R"("condition": {"drought": 1.5})", "condition.drought: expected a number from 0 to 1"},
                     std::pair{R"("condition": {"mossYears": -1})", "condition.mossYears: expected a number of at"},
                     std::pair{R"("condition": {"yearsDead": -1})", "condition.yearsDead: expected a number of at"},
                     std::pair{R"("condition": {"yearsToRot": 0})", "condition.yearsToRot: expected a number above 0"},
                     std::pair{R"("condition": {"rot": 1})", "condition: unknown key 'rot'"},
                     std::pair{R"("condition": {"storm": {"speed": -1}})", "condition.storm.speed: expected a number"}
                 })
            {
                assertError(std::string{R"({"objects": [{"form": {"type": "tree", )"} + parameters + "}}]}", error);
            }
            for (const auto& [plants, error] : {
                     std::pair{R"({})", "plants[0]: missing key 'form'"},
                     std::pair{R"({"form": "plane"})", "plants[0].form: a plant is a finite form"},
                     std::pair{R"({"form": "landscape"})", "plants[0].form: a plant is a finite form"},
                     std::pair{R"({"form": "box", "variants": 2})", "plants[0]: only trees have 'variants'"},
                     std::pair{R"({"form": "tree", "variants": 0})", "plants[0].variants: expected a whole number"},
                     std::pair{R"({"form": "tree", "density": -1})", "plants[0].density: expected a number of at least"},
                     std::pair{R"({"form": "tree", "size": [2, 1]})", "plants[0].size: expected the least and the"},
                     std::pair{R"({"form": "tree", "size": 0})", "plants[0].size: expected the least and the largest"},
                     std::pair{R"({"form": "tree", "height": 2})", "plants[0].height: expected"},
                     std::pair{R"({"form": "tree", "slope": [0, 91]})", "plants[0].slope: expected the flattest"},
                     std::pair{R"({"form": "tree", "age": 3})", "plants[0]: unknown key 'age'"},
                     std::pair{R"({"form": "box", "dead": 0.1})", "plants[0]: only trees have 'dead' ones"},
                     std::pair{R"({"form": "tree", "dead": 2})", "plants[0].dead: expected a number from 0 to 1"}
                 })
            {
                assertError(std::string{R"({"objects": [{"form": "landscape", "plants": [)"} + plants + "]}]}", error);
            }
            assertError(R"({"objects": [{"form": "box", "plants": []}]})", "objects[0]: only a landscape has 'plants'");
            assertError(R"({"objects": [{"form": "tree", "storm": {}}]})", "objects[0]: only a landscape has a 'storm'");
            assertError(R"({"objects": [{"form": "landscape", "storm": {"yearsAgo": -1}}]})",
                        "objects[0].storm.yearsAgo: expected a number of at least 0");
            assertError(
                R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "box"},
                {"form": "box", "placement": {"anchor": "ground"}}]}}]})",
                "operands[1].placement: an operand can't stand on the ground"
            );
            assertError(R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "box"}, {"form": "tree"}]}}]})",
                        "an operand is a solid: not a disc or a tree");
            assertError(R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "tree"}]}}]})",
                        "a layer's operand is a finite solid: not a plane, a disc or a tree");
            assertError(R"({"fog": [{"shape": "form", "form": "tree"}]})", "can't hold fog");
            assertError(R"({"objects": [{"form": {"type": "goursat", "hollowness": 1}}]})",
                        "objects[0].form.hollowness: expected a number from -1 to 0.9");
            assertError(R"({"objects": [{"form": {"type": "lathe", "profile": [[0, 1]]}}]})",
                        "objects[0].form.profile: expected from 2 to 64 points (radius, height)");
            assertError(R"({"objects": [{"form": {"type": "lathe", "profile": [[0, 1], [-1, 0]]}}]})",
                        "objects[0].form.profile[1]: expected a radius of at least 0");
            assertError(R"({"objects": [{"form": {"type": "lathe", "smoothing": 181}}]})",
                        "objects[0].form.smoothing: expected a number from 0 to 180");
            assertError(R"({"objects": [{"form": "box", "placement": {"scale": [1, 0, 1]}}]})",
                        "objects[0].placement.scale: expected a scale other than 0");
            assertError(R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"noise": "perlin", "octaves": 9}}}}]})",
                        "objects[0].material.channels.diffusion.octaves: expected a whole number from 1 to 8");
            assertError(R"({"camera": {"fieldOfView": 180}})",
                        "camera.fieldOfView: expected an angle above 0 and below 180");
            assertError(R"({"camera": {"target": [0, 0, 0]}})", "camera: unknown key 'target'");
            assertError(R"({"camera": {"sensor": "film"}})", "camera.sensor: unknown value 'film'");
            assertError(R"({"camera": {"palette": "grey"}})", "camera.palette: unknown value 'grey'");
            assertError(R"({"camera": {"temperatureRange": [30, 20]}})",
                        "camera.temperatureRange: expected two temperatures in degrees Celsius, the higher one second");
            assertError(R"({"camera": {"sensor": "infrared", "device": {}}})",
                        "camera.device: only an image intensifier and a thermal camera have a 'device'");
            assertError(R"({"camera": {"sensor": "thermal", "device": {"resolution": 50}}})",
                        "camera.device: unknown key 'resolution'");
            assertError(R"({"camera": {"sensor": "intensifier-2", "device": {"signalToNoise": 0}}})",
                        "camera.device.signalToNoise: expected a number above 0");
            assertError(R"({"heat": {"air": -300}})", "heat.air: expected a temperature above -273.15");
            assertError(R"({"heat": {"ground": 10}})", "heat: unknown key 'ground'");
            assertError(R"({"objects": [{"form": "sphere", "temperature": "hot"}]})",
                        "objects[0].temperature: expected a number");
            assertError(R"({"objects": [{"form": "sphere", "temperature": {"value": 30, "span": 5}}]})",
                        "objects[0].temperature: a 'span' needs a 'pattern'");
            assertError(R"({"objects": [{"form": "sphere", "temperature": {"conductance": 5}}]})",
                        "objects[0].temperature: a 'conductance' needs a 'value'");
            assertError(R"({"heat": {"wind": -1}})", "heat.wind: expected a number of at least 0");
            assertError(R"({"heat": {"dailyRange": -1}})", "heat.dailyRange: expected a number of at least 0");
            assertError(R"({"heat": {"humidity": 101}})", "heat.humidity: expected a number from 0 to 100");
            assertError(R"({"heat": {"pressure": -1}})", "heat.pressure: expected a number of at least 0");
            assertError(R"({"heat": {"unitsPerMeter": 0}})", "heat.unitsPerMeter: expected a number above 0");
            assertError(R"({"objects": [{"form": "sphere", "material": {"heat": {"substance": "cheese"}}}]})",
                        "objects[0].material.heat.substance: unknown value 'cheese'");
            assertError(R"({"objects": [{"form": "sphere", "material": {"heat": {"thickness": -1}}}]})",
                        "objects[0].material.heat.thickness: expected a number of at least 0");
            assertError(R"({"lights": [{"type": "sphere", "efficacy": 0}]})",
                        "lights[0].efficacy: expected a number above 0");
            assertError(R"({"lights": [{"type": "directional", "efficacy": 90}]})",
                        "lights[0]: unknown key 'efficacy'");
            assertError(R"({"fog": [{"dropletSize": 0}]})", "fog[0].dropletSize: expected a number above 0");
            assertError(R"({"objects": [{"form": "sphere", "material": {"heat": {"emissivity": 1.1}}}]})",
                        "objects[0].material.heat.emissivity: expected a number from 0 to 1");
            assertError(R"({"objects": [{"form": "sphere", "material": {"heat": {"refractionIndex": 0}}}]})",
                        "objects[0].material.heat.refractionIndex: expected a number above 0");
            assertError(R"({"lights": [{"type": "point", "temperature": 60}]})",
                        "lights[0]: unknown key 'temperature'");
            assertError(R"({"objects": [{"form": {"type": "csg", "operation": "xor"}}]})",
                        "objects[0].form.operation: unknown value 'xor'");
            assertError(R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}]}}]})",
                        "objects[0].form.operands: expected two operands");
            assertError(
                R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "disc"}]}}]})",
                "objects[0].form.operands[1].form: an operand is a solid"
            );
            assertError(
                R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"placement": {}}]}}]})",
                "objects[0].form.operands[1]: missing key 'form'"
            );
            assertError(R"({"objects": [{"form": {"type": "csg", "operands": ["sphere", "box"]}}]})",
                        "objects[0].form.operands[0]: expected an object");
            assertError(
                R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "box", )"
                R"("material": {"type": "wood"}}]}}]})",
                "objects[0].form.operands[1].material.type: unknown value 'wood'"
            );
            assertError(R"({"objects": [{"form": "disc", "material": {"type": "translucent", "translucency": 1.5}}]})",
                        "objects[0].material.translucency: expected a number from 0 to 1");
            assertError(R"({"objects": [{"form": "sphere", "material": {"type": "plastic", "metalness": 1.5}}]})",
                        "objects[0].material.metalness: expected a number from 0 to 1");
            assertError(R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "method": "walk"}}]})",
                        "objects[0].material.method: unknown value 'walk'");
            assertError(R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "anisotropy": 1.5}}]})",
                        "objects[0].material.anisotropy: expected a number from -1 to 1");
            assertError(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "cloudiness": -0.1}}]})",
                        "objects[0].material.cloudiness: expected a number from 0 to 1");
            assertError(R"({"objects": [{"form": "sphere", "material": {"channels": {"translucence": 1}}}]})",
                        "objects[0].material.channels: unknown key 'translucence'");
            assertError(R"({"objects": [{"form": "sphere", "material": {"type": "emissive", "brightness": -1}}]})",
                        "objects[0].material.brightness: expected a number of at least 0");
            assertError(R"({"background": {"brightness": 2, "sky": {}}})",
                        "background: expected one of 'color' (with a 'brightness'), 'environment' or 'sky'");
            assertError(R"({"background": {"brightness": 2}})",
                        "background: expected one of 'color' (with a 'brightness'), 'environment' or 'sky'");
            assertError(R"({"background": {"color": {"srgb": "#ffffff"}, "portals": []}})",
                        "background: 'portals' need an 'environment', a 'sky' with air or an 'environmentLight'");
            assertError(R"({"background": {"color": {"srgb": "#ffffff"}, "environmentLight": false, "portals": []}})",
                        "background: 'portals' need an 'environment', a 'sky' with air or an 'environmentLight'");
            assertError(R"({"background": {"sky": {}, "environmentLight": true}})",
                        "background: 'environmentLight' needs a 'color' or a 'sky' without 'air'");
            assertError(R"({"background": {"sky": {"air": true}, "environmentLight": true}})",
                        "background: 'environmentLight' needs a 'color' or a 'sky' without 'air'");
            assertError(R"({"background": {"sky": {"air": false}, "portals": []}})",
                        "background: 'portals' need an 'environment', a 'sky' with air or an 'environmentLight'");
            assertError(R"({"background": {"sky": {"stars": {"seed": -1}}}})",
                        "background.sky.stars.seed: expected a whole number from 0 to 1073741824");
            assertError(R"({"background": {"sky": {"stars": {"galaxy": 1.5}}}})",
                        "background.sky.stars.galaxy: expected a number from 0 to 1");
            assertError(R"({"background": {"sky": {"stars": {"count": 9000}}}})",
                        "background.sky.stars: unknown key 'count'");
            assertError(R"({"background": {"sky": {"sun": {"temperature": 0}}}})",
                        "background.sky.sun.temperature: expected a number above 0");
            assertError(R"({"background": {"sky": {"sun": {"inclination": 40}}}})",
                        "background.sky.sun: unknown key 'inclination'");
            assertError(R"({"background": {"sky": {"day": 0}}})",
                        "background.sky.day: expected a number of at least 1");
            assertError(R"({"background": {"sky": {"suns": [{"distance": 3e7}]}}})",
                        "background.sky.suns[0]: a further sun needs its 'distance' and its 'period' around the first "
                        "one");
            assertError(R"({"background": {"sky": {"clouds": [{}, {"cover": 2}]}}})",
                        "background.sky.clouds[1].cover: expected a number from 0 to 1");
            assertError(R"({"background": {"sky": {"air": false, "clouds": [{}]}}})",
                        "background.sky: 'clouds' need 'air'");
            assertError(R"({"background": {"sky": {"bodies": [{}, {"inclination": 181}]}}})",
                        "background.sky.bodies[1].inclination: expected a number from 0 to 180");
            assertError(R"({"background": {"sky": {"bodies": [{"bands": 0.5}]}}})",
                        "background.sky.bodies[0]: unknown key 'bands'");
            assertError(R"({"background": {"sky": {"bodies": [{"surface": "gas", "craters": 0.5}]}}})",
                        "background.sky.bodies[0]: unknown key 'craters'");
            assertError(R"({"background": {"sky": {"bodies": [{"rings": {"opacity": 2}}]}}})",
                        "background.sky.bodies[0].rings.opacity: expected a number from 0 to 1");
            assertError(R"({"ambient": {"backgroundShare": 1, "brightness": 1}})",
                        "ambient: expected a 'backgroundShare' or a 'color' and a 'brightness'");
            assertError(R"({"ambient": {"backgroundShare": -1}})",
                        "ambient.backgroundShare: expected a number of at least 0");
            assertError(R"({"lights": [{"type": "point", "showsDisc": true}]})", "lights[0]: unknown key 'showsDisc'");
            assertError(R"({"background": {"sky": {}, "portals": [{"size": [1, 2]}]}})",
                        "background.portals[0]: missing key 'position'");
            assertError(R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0]}]}})",
                        "background.portals[0]: missing key 'size'");
            assertError(R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0], "size": [1, 0]}]}})",
                        "background.portals[0].size[1]: expected a number above 0");
            assertError(R"({"background": {"sky": {}, "portals": [{"position": [0, 0, 0], "size": [1, 2, 3]}]}})",
                        "background.portals[0].size: expected an array of 2 numbers");
            assertError(R"({"background": {"sky": {}, "portals": [)"
                        R"({"position": [0, 0, 0], "size": [1, 2], "normal": 1}]}})",
                        "background.portals[0]: unknown key 'normal'");
        }

        TEST_METHOD(rejectsWrongFogs)
        {
            assertError(R"({"fog": {}})", "fog: expected an array");
            assertError(R"({"fog": [{"density": 1}]})", "fog[0]: unknown key 'density'");
            assertError(R"({"fog": [{}, {"distance": 0}]})", "fog[1].distance: expected a number above 0");
            assertError(R"({"fog": [{"anisotropy": 1}]})", "fog[0].anisotropy: expected a number above -1 and below 1");
            assertError(R"({"fog": [{"shape": "cone"}]})", "fog[0].shape: ");
            assertError(R"({"fog": [{"position": [0, 0, 0]}]})",
                        "fog[0]: 'position' needs a 'shape': 'box', 'ellipsoid' or 'form'");
            assertError(R"({"fog": [{"shape": "form"}]})", "fog[0]: missing key 'form'");
            assertError(
                R"({"fog": [{"shape": "form", "form": "disc"}]})", "fog[0].form: a disc and a tree can't hold fog"
            );
            assertError(R"({"fog": [{"shape": "form", "form": "torus", "scale": 0}]})", "fog[0].scale: ");
            assertError(R"({"fog": [{"shape": "form", "form": "torus", "size": 1}]})",
                        "fog[0]: 'size' needs a 'shape': 'box' or 'ellipsoid'");
            assertError(R"({"fog": [{"shape": "box", "form": "torus"}]})", "fog[0]: 'form' needs a 'shape': 'form'");
            assertError(R"({"fog": [{"scale": 2}]})", "fog[0]: 'scale' needs a 'shape': 'form'");
            assertError(R"({"fog": [{"softness": 1}]})",
                        "fog[0]: 'softness' needs a 'shape': 'box', 'ellipsoid' or 'form'");
            assertError(R"({"fog": [{"shape": "box", "size": [1, 0, 1]}]})", "fog[0].size: expected sizes above 0");
            assertError(R"({"fog": [{"shape": "box", "softness": 2}]})", "fog[0].softness: ");
            assertError(R"({"fog": [{"falloffHeight": -1}]})",
                        "fog[0].falloffHeight: expected a number of at least 0");
            assertError(R"({"fog": [{"wisps": 1.5}]})", "fog[0].wisps: ");
            assertError(R"({"fog": [{"wispSize": 0}]})", "fog[0].wispSize: expected a number above 0");
            assertError(R"({"fog": [{"wispSeed": -1}]})", "fog[0].wispSeed: ");
        }

        // A fog's values, one size for all three; what has no effect isn't written: the place of a fog that is
        // everywhere, the base height without a falloff, the wisps' size and seed without wisps
        TEST_METHOD(readsAndWritesFogs)
        {
            const auto scene = readOk(
                R"({"fog": [{"distance": 8}, {"name": "steam", "shape": "ellipsoid", "position": [0, 1, 2], "size": 3,)"
                R"( "softness": 1, "wisps": 0.5, "wispSize": 0.2, "wispSeed": 4}]})"
            );
            Assert::AreEqual(Two<ASizeT>(), scene.fogs.size(), L"two fogs", LINE_INFO());
            FogModel mist;
            mist.distance = static_cast<Float>(8);
            Assert::IsTrue(scene.fogs[0] == mist, L"the defaults but for its distance", LINE_INFO());
            FogModel steam;
            steam.name = "steam";
            steam.shape = raytracer::FogShape::Ellipsoid;
            steam.position = Float3(Zero<Float>(), One<Float>(), Two<Float>());
            steam.size = Float3(static_cast<Float>(3));
            steam.softness = One<Float>();
            steam.wisps = Half<Float>();
            steam.wispSize = static_cast<Float>(0.2);
            steam.wispSeed = 4;
            Assert::IsTrue(scene.fogs[1] == steam, L"every value", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());

            auto without = scene;
            without.fogs.resize(1);
            without.fogs[0].position = One<Float3>();
            without.fogs[0].softness = One<Float>();
            without.fogs[0].baseHeight = One<Float>();
            without.fogs[0].wispSeed = 3;
            const auto plain = writeSceneJson(without);
            for (const auto* const key : {"position", "softness", "baseHeight", "wispSeed"})
            {
                Assert::IsTrue(plain.find(key) == std::string::npos, wide(plain).c_str(), LINE_INFO());
            }
            without.fogs.clear();
            Assert::IsTrue(writeSceneJson(without).find("fog") == std::string::npos, L"no fog", LINE_INFO());
        }

        // A fog's form, CSG forms with their operands too, and its scale and softness; the size of a box isn't
        // written with it, nor a form with a box
        TEST_METHOD(readsAndWritesAFogsForm)
        {
            const auto scene = readOk(
                R"({"fog": [{"shape": "form", "position": [0, 1, 2], "scale": 2, "form": {"type": "csg", "operands": [)"
                R"({"form": "box"}, {"form": "sphere", "placement": {"scale": 0.8}}]}}, )"
                R"({"shape": "form", "form": "torus", "softness": 0.5}]})"
            );
            Assert::AreEqual(Two<ASizeT>(), scene.fogs.size(), L"two fogs", LINE_INFO());
            const auto& csg = scene.fogs[0];
            Assert::IsTrue(csg.shape == raytracer::FogShape::Form, L"a form", LINE_INFO());
            Assert::IsTrue(csg.form.kind == FormKind::CSG, L"CSG", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), csg.form.operands.size(), L"its operands", LINE_INFO());
            Assert::IsTrue(allTrue(csg.scale == Two<Float3>()), L"one scale for all axes", LINE_INFO());
            Assert::IsTrue(scene.fogs[1].form == FormModel::of(FormKind::Torus), L"a torus", LINE_INFO());
            Assert::AreEqual(Half<Float>(), scene.fogs[1].softness, L"its softness", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());

            auto hidden = scene;
            hidden.fogs[0].size = Two<Float3>();
            Assert::IsTrue(writeSceneJson(hidden).find("size") == std::string::npos, L"no size", LINE_INFO());
            hidden.fogs.resize(1);
            hidden.fogs[0].shape = raytracer::FogShape::Box;
            const auto box = writeSceneJson(hidden);
            Assert::IsTrue(box.find("csg") == std::string::npos, wide(box).c_str(), LINE_INFO());
            Assert::IsTrue(box.find("scale") == std::string::npos, wide(box).c_str(), LINE_INFO());
        }

        // A sky's stars and whether it has air: what isn't the default is written, and the seed
        TEST_METHOD(readsAndWritesASkysStars)
        {
            const auto scene = readOk(
                R"({"background": {"environmentLight": true, "sky": {"air": false, "stars": {"seed": 7,)"
                R"( "brightness": 1e6, "galaxy": 0.25, "galaxyTilt": 90, "galaxyNode": 10, "galaxyCenter": -20}}}})"
            );
            const auto& background = scene.background;
            Assert::IsTrue(background.kind == BackgroundKind::Sky && !background.air, L"space", LINE_INFO());
            Assert::IsTrue(background.environmentLight, L"a light", LINE_INFO());
            const auto expected = StarsModel{
                7, static_cast<Float>(1e6), static_cast<Float>(0.25), static_cast<Float>(90), static_cast<Float>(10),
                static_cast<Float>(-20)
            };
            Assert::IsTrue(background.stars == expected, L"its stars", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());

            const auto night = readOk(R"({"background": {"sky": {"stars": {}}}})");
            Assert::AreEqual(One<Float>(), night.background.airglow, L"the Earth's glow", LINE_INFO());
            auto glowing = night;
            glowing.background.airglow = static_cast<Float>(30);
            Assert::IsTrue(readOk(writeSceneJson(glowing)).background.airglow == static_cast<Float>(30),
                           L"a brighter one", LINE_INFO());
            assertError(R"({"background": {"sky": {"airglow": -1}}})",
                        "background.sky.airglow: expected a number of at least 0");
            Assert::IsTrue(night.background.air && night.background.stars == StarsModel{}, L"defaults", LINE_INFO());
            const auto written = writeSceneJson(night);
            Assert::IsTrue(readOk(written) == night, wide(written).c_str(), LINE_INFO());
            Assert::IsTrue(written.find(R"("stars": {"seed": 1})") != std::string::npos, wide(written).c_str(),
                           LINE_INFO());
            Assert::IsTrue(written.find("air") == std::string::npos, wide(written).c_str(), LINE_INFO());
            Assert::IsFalse(readOk(R"({"background": {"sky": {}}})").background.stars.has_value(), L"none",
                            LINE_INFO());
        }

        // A sky's clouds with every value they have, and by their kinds' defaults
        TEST_METHOD(readsAndWritesASkysClouds)
        {
            const auto scene = readOk(
                R"({"background": {"sky": {"clouds": [{"name": "veil", "size": 5000, "kind": "cirrus", "seed": 3,)"
                R"( "cover": 0.25, "height": 8000, "thickness": 700, "distance": 900, "rain": 0.03,)"
                R"( "windSpeed": 12, "windDirection": 90}, {"kind": "stratocumulus"}, {},)"
                R"( {"kind": "cumulonimbus", "rain": 0}]}}})"
            );
            const auto& clouds = scene.background.clouds;
            using raytracer::sky::CloudKind;
            Assert::AreEqual(static_cast<ASizeT>(4), clouds.size(), L"four layers", LINE_INFO());
            const auto expected = CloudsModel{
                "veil", CloudKind::Cirrus, 3, static_cast<Float>(0.25), static_cast<Float>(8000),
                static_cast<Float>(700), static_cast<Float>(5000), static_cast<Float>(900), static_cast<Float>(0.03),
                static_cast<Float>(12), static_cast<Float>(90)
            };
            Assert::IsTrue(clouds[0] == expected, L"the veil", LINE_INFO());
            Assert::IsTrue(clouds[1] == CloudsModel::of(CloudKind::Stratocumulus), L"a kind's own", LINE_INFO());
            Assert::IsTrue(clouds[2] == CloudsModel{}, L"cumulus", LINE_INFO());
            Assert::IsTrue(CloudsModel::of(CloudKind::Cumulonimbus).rain > Zero<Float>(), L"storms rain", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), clouds[3].rain, L"this one doesn't", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"({"kind": "stratocumulus", "seed": 1})") != std::string::npos,
                           wide(text).c_str(), LINE_INFO());

            // without air they stay with the model alone
            auto space = scene;
            space.background.air = false;
            const auto written = writeSceneJson(space);
            Assert::IsTrue(written.find("clouds") == std::string::npos, wide(written).c_str(), LINE_INFO());
        }

        // A sky's suns, moons and planets with every value they have, and by their defaults
        TEST_METHOD(readsAndWritesASkysSunsAndBodies)
        {
            const auto scene = readOk(
                R"({"background": {"sky": {"sun": {"name": "A", "temperature": 5000, "radius": 6e5, "brightness": 0.9,)"
                R"( "distance": 1.4e8, "period": 687, "start": 10, "eccentricity": 0.09, "nearest": 251},)"
                R"( "day": 600, "suns": [{"name": "B", "temperature": 3400, "radius": 3e5, "brightness": 2,)"
                R"( "distance": 3e7, "period": 40, "inclination": 12, "node": 30, "start": -20,)"
                R"( "eccentricity": 0.3, "nearest": 70}], "bodies": [)"
                R"({"name": "moon", "distance": 3e5, "period": 9, "inclination": 170, "node": 3, "start": 4,)"
                R"( "eccentricity": 0, "nearest": 9, "radius": 2000, "color": {"srgb": "#c0a080"}, "seed": 5,)"
                R"( "brightness": 10, "plains": 0.1,)"
                R"( "craters": 0.7, "axialTilt": 6, "rotationPeriod": 2}, {"name": "giant", "around": "sun",)"
                R"( "surface": "gas", "bands": 0.8, "turbulence": 0.2, "rings": {"inner": 1.5, "outer": 2.5,)"
                R"( "color": {"srgb": "#ffffff"}, "opacity": 0.4}}]}}})"
            );
            const auto& background = scene.background;
            Assert::IsTrue(background.sun.name == "A" && background.sun.temperature == static_cast<Float>(5000)
                               && background.day == static_cast<Float>(600),
                           L"the sun", LINE_INFO());
            Assert::IsTrue(
                background.sun.orbit
                    == OrbitModel{static_cast<Float>(1.4e8), static_cast<Float>(687), Zero<Float>(), Zero<Float>(),
                                  static_cast<Float>(10), static_cast<Float>(0.09), static_cast<Float>(251)},
                L"the planet's orbit", LINE_INFO()
            );
            Assert::AreEqual(One<ASizeT>(), background.suns.size(), L"another", LINE_INFO());
            Assert::IsTrue(
                background.suns[0].orbit
                    == OrbitModel{static_cast<Float>(3e7), static_cast<Float>(40), static_cast<Float>(12),
                                  static_cast<Float>(30), static_cast<Float>(-20), static_cast<Float>(0.3),
                                  static_cast<Float>(70)},
                L"its orbit", LINE_INFO()
            );
            Assert::AreEqual(Two<ASizeT>(), background.bodies.size(), L"two bodies", LINE_INFO());
            const auto& moon = background.bodies[0];
            Assert::IsTrue(moon.around == OrbitCenter::Planet && moon.seed == 5
                               && moon.craters == static_cast<Float>(0.7)
                               && moon.rotationPeriod == static_cast<Float>(2) && !moon.rings,
                           L"the moon", LINE_INFO());
            const auto& giant = background.bodies[1];
            Assert::IsTrue(giant.around == OrbitCenter::Sun && giant.surface == raytracer::sky::SurfaceKind::Gas
                               && giant.bands == static_cast<Float>(0.8) && giant.rings
                               && giant.rings->opacity == static_cast<Float>(0.4),
                           L"the giant", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(writeSceneJson(readOk(text)) == text, wide(text).c_str(), LINE_INFO());

            const auto plain = readOk(
                R"({"background": {"sky": {"sun": {}, "bodies": [{}, {"surface": "gas", "rings": {}}]}}})"
            );
            Assert::IsTrue(plain.background.sun == SunModel::earths(), L"the Sun", LINE_INFO());
            Assert::IsTrue(plain.background.bodies[0] == CelestialBodyModel{}, L"the Moon", LINE_INFO());
            Assert::IsTrue(plain.background.bodies[1].rings == RingsModel{}, L"Saturn's rings", LINE_INFO());
            const auto written = writeSceneJson(plain);
            Assert::IsTrue(readOk(written) == plain, wide(written).c_str(), LINE_INFO());
            Assert::IsTrue(written.find("\"sun\"") == std::string::npos, wide(written).c_str(), LINE_INFO());
        }

        // A sky's portals: their place, rotation and size, a rotation left out unturned; written back the same
        TEST_METHOD(readsAndWritesASkysPortals)
        {
            const auto scene = readOk(
                R"({"background": {"sky": {"time": 12}, "portals": [)"
                R"({"name": "window", "position": [-4, 1.7, 0.5], "rotation": [0, 90, 0], "size": [8.2, 3.4]},)"
                R"({"position": [1, 1, -3], "size": [0.9, 2]}]}})"
            );
            Assert::IsTrue(scene.background.kind == BackgroundKind::Sky, L"a sky", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), scene.background.portals.size(), L"two portals", LINE_INFO());
            const auto& window = scene.background.portals[0];
            Assert::AreEqual(std::string{"window"}, window.name, L"its name", LINE_INFO());
            Assert::IsTrue(
                allTrue(window.position == Float3(static_cast<Float>(-4), static_cast<Float>(1.7), Half<Float>())),
                L"its middle", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(window.rotation == Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>())),
                L"its rotation", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(window.size == Float2(static_cast<Float>(8.2), static_cast<Float>(3.4))), L"its size",
                LINE_INFO()
            );
            const auto& door = scene.background.portals[1];
            Assert::IsTrue(door.name.empty() && allTrue(door.rotation == Zero<Float3>()), L"unturned", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            const auto firstRotation = text.find("\"rotation\"");
            Assert::IsTrue(
                firstRotation != std::string::npos && text.find("\"rotation\"", firstRotation + 1) == std::string::npos,
                L"the window's rotation alone", LINE_INFO()
            );
            // a colour has none: those of the model stay with it
            auto plain = scene;
            plain.background.kind = BackgroundKind::Color;
            Assert::IsTrue(writeSceneJson(plain).find("portals") == std::string::npos, L"not written", LINE_INFO());
        }

        // A colour that lights as an environment light, with its portals; an ambient light that follows the background;
        // a sun's disc: written where they aren't the default, and read back
        TEST_METHOD(readsAndWritesAColoursLightItsSunAndTheAmbientLightThatFollowsIt)
        {
            const auto scene = readOk(
                R"({"background": {"color": {"linear-srgb": [0.1, 0.2, 0.4]}, "environmentLight": true, "portals": [)"
                R"({"position": [1, 1, -3], "size": [0.9, 2]}]}, "ambient": {"backgroundShare": 0.25}, "lights": [)"
                R"({"type": "directional", "angularRadius": 2, "showsDisc": true}]})"
            );
            Assert::IsTrue(scene.background.kind == BackgroundKind::Color, L"a colour", LINE_INFO());
            Assert::IsTrue(scene.background.environmentLight, L"as a light", LINE_INFO());
            Assert::AreEqual(One<ASizeT>(), scene.background.portals.size(), L"its portal", LINE_INFO());
            Assert::IsTrue(scene.ambient.backgroundShare == static_cast<Float>(0.25), L"the share", LINE_INFO());
            Assert::IsTrue(scene.lights[0].showsDisc, L"the disc", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());

            const auto plain = readOk(R"({"background": {"color": {"srgb": "#ffffff"}}, "lights": [)"
                                      R"({"type": "directional", "angularRadius": 2}]})");
            Assert::IsFalse(
                plain.background.environmentLight || plain.ambient.backgroundShare || plain.lights[0].showsDisc,
                L"off by default", LINE_INFO()
            );
            const auto plainText = writeSceneJson(plain);
            Assert::IsTrue(
                plainText.find("environmentLight") == std::string::npos
                    && plainText.find("backgroundShare") == std::string::npos
                    && plainText.find("showsDisc") == std::string::npos,
                wide(plainText).c_str(), LINE_INFO()
            );
        }

        // A measured spectrum by a file's name (read once, shared) or written into the scene; written back the same
        TEST_METHOD(readsAndWritesMeasuredSpectra)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto scene = readSceneJson(R"({"lights": [
                {"type": "point", "color": {"spectrum": "cie-tcs09"}},
                {"type": "point", "color": {"spectrum": {"start": 400, "step": 100, "values": [0.2, 0.6, 1, 0.4]}}},
                {"type": "point", "gel": {"spectrum": "cie-tcs09"}},
                {"type": "point", "color": {"spectrum": {"start": 500, "values": [0.5]}}}
            ]})");
            std::filesystem::current_path(previous);
            if (!scene)
            {
                Assert::Fail(wide(scene.error()).c_str(), LINE_INFO());
            }
            const auto& lights = scene->lights;
            Assert::IsTrue(lights[0].color.space == ColorSpace::Spectrum && lights[0].color.spectrum, L"a file",
                           LINE_INFO());
            Assert::AreEqual(std::string{"cie-tcs09"}, lights[0].color.spectrum->file, L"its name", LINE_INFO());
            Assert::IsTrue(lights[2].gel && lights[2].gel->spectrum == lights[0].color.spectrum, L"read once",
                           LINE_INFO());
            const auto& embedded = *lights[1].color.spectrum;
            Assert::IsTrue(embedded.file.empty(), L"in the scene", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(400), embedded.first, L"start", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100), embedded.step, L"step", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, embedded.values.size(), L"values", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, lights[3].color.spectrum->values.size(), L"one value", LINE_INFO());

            const auto written = writeSceneJson(*scene);
            Assert::IsTrue(written.find(R"("spectrum": "cie-tcs09")") != std::string::npos, wide(written).c_str(),
                           LINE_INFO());
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto again = readSceneJson(written);
            std::filesystem::current_path(previous);
            Assert::IsTrue(again.has_value() && *again == *scene, L"round trip", LINE_INFO());
        }

        // A measured emission by a file of data/emissions (read once, shared) or written into the scene; written back
        // the same
        TEST_METHOD(readsAndWritesMeasuredEmissions)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto scene = readSceneJson(R"({"lights": [
                {"type": "point", "color": {"emission": "cie-d50"}},
                {"type": "point", "color": {"emission": {"start": 400, "step": 100, "values": [0.2, 0.6, 1, 0.4]}}},
                {"type": "point", "color": {"emission": "cie-d50"}},
                {"type": "point", "color": {"spectrum": "cie-tcs09"}}
            ]})");
            const auto missing = readSceneJson(R"({"lights": [{"type": "point", "color": {"emission": "cie-tcs09"}}]})");
            std::filesystem::current_path(previous);
            if (!scene)
            {
                Assert::Fail(wide(scene.error()).c_str(), LINE_INFO());
            }
            const auto& lights = scene->lights;
            Assert::IsTrue(lights[0].color.space == ColorSpace::Emission && lights[0].color.spectrum, L"a file",
                           LINE_INFO());
            Assert::AreEqual(std::string{"cie-d50"}, lights[0].color.spectrum->file, L"its name", LINE_INFO());
            Assert::IsTrue(lights[2].color.spectrum == lights[0].color.spectrum, L"read once", LINE_INFO());
            Assert::IsTrue(lights[1].color.space == ColorSpace::Emission && lights[1].color.spectrum->file.empty(),
                           L"in the scene", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, lights[1].color.spectrum->values.size(), L"values", LINE_INFO());
            Assert::IsTrue(lights[3].color.space == ColorSpace::Spectrum, L"a spectrum beside it", LINE_INFO());
            Assert::IsFalse(missing.has_value(), L"not a file of data/emissions", LINE_INFO());

            const auto written = writeSceneJson(*scene);
            Assert::IsTrue(written.find(R"("emission": "cie-d50")") != std::string::npos, wide(written).c_str(),
                           LINE_INFO());
            Assert::IsTrue(written.find(R"("emission": {"start": 400)") != std::string::npos, wide(written).c_str(),
                           LINE_INFO());
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            const auto again = readSceneJson(written);
            std::filesystem::current_path(previous);
            Assert::IsTrue(again.has_value() && *again == *scene, L"round trip", LINE_INFO());
        }

        // A parametric spectrum: bands and edges, tabulated every nm; {} is 1 everywhere; written back as its shape
        TEST_METHOD(readsAndWritesParametricSpectra)
        {
            const auto scene = readSceneJson(R"({"lights": [
                {"type": "point", "color": {"emission": {"bands": [{"peak": 450, "width": 20},
                                                                   {"peak": 610, "width": 25, "height": 0.6}]}}},
                {"type": "point", "gel": {"spectrum": {"edges": [{"wavelength": 500, "width": 15, "above": 0.9},
                                                                 {"wavelength": 600, "width": 0, "below": 1, "above": 0}]}}},
                {"type": "point", "color": {"spectrum": {}}}
            ]})");
            if (!scene)
            {
                Assert::Fail(wide(scene.error()).c_str(), LINE_INFO());
            }
            const auto& lights = scene->lights;
            const auto& bands = lights[0].color;
            Assert::IsTrue(bands.space == ColorSpace::Emission && bands.spectrum && bands.spectrum->shape, L"a shape",
                           LINE_INFO());
            Assert::AreEqual(ASizeT{2}, bands.spectrum->shape->bands.size(), L"two bands", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), bands.spectrum->shape->bands[1].height, L"a height", LINE_INFO());
            Assert::AreEqual(One<Float>(), bands.spectrum->shape->bands[0].height, L"1 by default", LINE_INFO());
            Assert::AreEqual(ASizeT{401}, bands.spectrum->values.size(), L"tabulated", LINE_INFO());
            const auto& filter = lights[1].gel->spectrum->shape->edges;
            Assert::AreEqual(ASizeT{2}, filter.size(), L"two edges", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), filter[0].below, L"0 below by default", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9), filter[0].above, L"above", LINE_INFO());
            Assert::IsTrue(lights[2].color.spectrum->shape == SpectrumShape{}, L"flat", LINE_INFO());

            const auto written = writeSceneJson(*scene);
            Assert::IsTrue(written.find(R"({"peak": 450, "width": 20})") != std::string::npos, wide(written).c_str(),
                           LINE_INFO());
            Assert::IsTrue(written.find(R"("spectrum": {})") != std::string::npos, wide(written).c_str(), LINE_INFO());
            const auto again = readSceneJson(written);
            Assert::IsTrue(again.has_value() && *again == *scene, L"round trip", LINE_INFO());
            Assert::AreEqual(written, writeSceneJson(*again), L"written the same", LINE_INFO());
        }

        TEST_METHOD(rejectsMeasuredSpectraThatArentOnes)
        {
            assertError(R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": [1, 2]}}}]})",
                        "lights[0].color.spectrum: missing key 'step'");
            assertError(R"({"lights": [{"type": "point", "color": {"spectrum": {"step": 5, "values": [1]}}}]})",
                        "lights[0].color.spectrum: missing key 'start'");
            assertError(R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": []}}}]})",
                        "lights[0].color.spectrum.values: expected a value at least");
            assertError(
                R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "step": 5, )"
                R"("values": [1, -1]}}}]})",
                "lights[0].color.spectrum.values[1]: expected a number of at least 0"
            );
            assertError(R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 0, "values": [1]}}}]})",
                        "lights[0].color.spectrum.start: expected a number above 0");
            assertError(
                R"({"lights": [{"type": "point", "color": {"spectrum": {"start": 400, "values": [1], "end": 1}}}]})",
                "lights[0].color.spectrum: unknown key 'end'"
            );
            assertError(R"({"lights": [{"type": "point", "color": {"spectrum": "no-such-spectrum"}}]})",
                        "lights[0].color.spectrum: spectra/no-such-spectrum.csv: not found");
        }

        // A CSG form that code built without operands is written with none and reads back so: no form, but a file
        TEST_METHOD(aCsgFormWithoutOperandsReadsBackAsWritten)
        {
            auto scene = SceneModel{};
            auto& object = scene.objects.emplace_back();
            object.name = "empty";
            object.form = FormModel::of(FormKind::CSG);
            object.form.operands.clear();
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"operands\": []") != std::string::npos, L"written without any", LINE_INFO());
            const auto read = readOk(text);
            Assert::IsTrue(read == scene, L"the same model", LINE_INFO());
            Assert::IsTrue(compileForm(read.objects[0].form) == nullptr, L"no form", LINE_INFO());
        }

        TEST_METHOD(csgFormsNestAtMostAsDeepAsTheRaytracerTakesThem)
        {
            // the default CSG form as the second operand of the default CSG form, and so on
            const auto nested = [](const ASizeT depth)
            {
                std::string text = R"("csg")";
                for (auto level = One<ASizeT>(); level < depth; ++level)
                {
                    text = R"({"type": "csg", "operands": [{"form": "sphere"}, {"form": )" + text + "}]}";
                }
                return R"({"objects": [{"form": )" + text + "}]}";
            };
            const auto deepest = readOk(nested(raytracer::CSGNode::MaxDepth));
            Assert::AreEqual(raytracer::CSGNode::MaxDepth, csgDepth(deepest.objects[0].form), L"read", LINE_INFO());
            Assert::IsTrue(compileForm(deepest.objects[0].form) != nullptr, L"compiled", LINE_INFO());
            assertError(nested(raytracer::CSGNode::MaxDepth + One<ASizeT>()), "CSG forms nest at most 16 deep");
        }

        TEST_METHOD(csgLayersTakeFiniteSolidsOnGrids)
        {
            const auto plate = readOk(
                R"({"objects": [{"form": {"type": "csg-layer", "positives": [{"form": "box", "placement": {"scale": )"
                R"([1, 0.15, 1]}}], "cutouts": [{"form": "cylinder", "placement": {"scale": [0.15, 0.3, 0.15]}, )"
                R"("count": [4, 1, 4], "spacing": [0.5, 0, 0.5]}]}}]})"
            );
            Assert::IsTrue(plate.objects[0].form == FormModel::of(FormKind::CSGLayer), L"the perforated plate",
                           LINE_INFO());
            assertError(R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "plane"}]}}]})",
                        "objects[0].form.cutouts[0].form: a layer's operand is a finite solid");
            assertError(
                R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "count": [2, 0, 1]}]}}]})",
                "objects[0].form.cutouts[0].count[1]: expected a whole number from 1 to 1048576"
            );
            assertError(
                R"({"objects": [{"form": {"type": "csg-layer", "cutouts": [{"form": "sphere", "count": [1024, 1024, )"
                R"(2]}]}}]})",
                "objects[0].form: a CSG layer has at most 1048576 solids, its grids' copies counted"
            );
            assertError(
                R"({"objects": [{"form": {"type": "csg", "operands": [{"form": "sphere"}, {"form": "box", )"
                R"("count": [2, 1, 1]}]}}]})",
                "objects[0].form.operands[1]: unknown key 'count'"
            );

            // 2^20 solids take 20 bits, 12 CSG nodes around them 12 more, a 13th one too many
            const auto nested = [](const ASizeT depth)
            {
                std::string text = R"({"type": "csg-layer", "positives": [{"form": "sphere", "count": [1024, 1024, )"
                                   R"(1]}], "cutouts": []})";
                for (auto level = Zero<ASizeT>(); level < depth; ++level)
                {
                    text = R"({"type": "csg", "operands": [{"form": "sphere"}, {"form": )" + text + "}]}";
                }
                return R"({"objects": [{"form": )" + text + "}]}";
            };
            Assert::AreEqual(ASizeT{32}, operandBits(readOk(nested(12)).objects[0].form), L"all bits", LINE_INFO());
            assertError(nested(13), "objects[0].form: the CSG forms within each other need more than 32 bits");
        }

        TEST_METHOD(scenesWithoutCameraHaveTheStartCamera)
        {
            const auto scene = readOk(R"({"camera": {"position": [0, 1, 5]}})");
            Assert::AreEqual(static_cast<Float>(5), scene.camera.position[2], L"position", LINE_INFO());
            Assert::IsTrue(allTrue(scene.camera.lookAt == Zero<Float3>()), L"looking at the origin", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(45), scene.camera.fieldOfView, L"field of view", LINE_INFO());
            Assert::IsTrue(readOk("{}").camera == CameraModel{}, L"the start camera", LINE_INFO());
            Assert::IsTrue(writeSceneJson(SceneModel{}).find("camera") == std::string::npos, L"left out", LINE_INFO());
        }

        // No lens: a pinhole. One with its defaults, and one with all it has, written as read
        TEST_METHOD(camerasHaveALens)
        {
            Assert::IsFalse(readOk("{}").camera.lens.has_value(), L"a pinhole", LINE_INFO());
            const auto plain = readOk(R"({"camera": {"lens": {}}})");
            Assert::IsTrue(plain.camera.lens == LensModel{}, L"the defaults", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.8), plain.camera.lens->fNumber, L"f/2.8", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(36), plain.camera.lens->sensorWidth, L"36 mm", LINE_INFO());
            Assert::IsFalse(plain.camera.lens->focusDistance.has_value(), L"at the look-at point", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(plain)).camera == plain.camera, L"kept, though empty", LINE_INFO());

            const auto set = readOk(
                R"({"camera": {"lens": {"fNumber": 1.4, "focusDistance": 3.5, "sensorWidth": 24, "blades": 7, "diffraction": false}}})"
            );
            const auto& lens = *set.camera.lens;
            Assert::AreEqual(static_cast<Float>(1.4), lens.fNumber, L"f-number", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3.5), *lens.focusDistance, L"focus", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(24), lens.sensorWidth, L"sensor", LINE_INFO());
            Assert::AreEqual(UInt_32{7}, lens.blades, L"blades", LINE_INFO());
            Assert::IsFalse(lens.diffraction, L"no diffraction", LINE_INFO());
            Assert::IsTrue(plain.camera.lens->diffraction, L"diffraction", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(set)).camera == set.camera, L"written as read", LINE_INFO());

            assertError(R"({"camera": {"lens": {"fNumber": 0}}})", "camera.lens.fNumber: expected a number above 0");
            assertError(R"({"camera": {"lens": {"focusDistance": -1}}})",
                        "camera.lens.focusDistance: expected a number above 0");
            assertError(R"({"camera": {"lens": {"blades": 2}}})",
                        "camera.lens.blades: expected 0 (a round opening) or a whole number of at least 3 blades");
            assertError(R"({"camera": {"lens": {"diffraction": 1}}})", "camera.lens.diffraction: expected true or false");
            assertError(R"({"camera": {"lens": {"aperture": 2}}})", "camera.lens: unknown key 'aperture'");
        }

        // Every sensor by its name; without one the human eye, in the device's palette and without gain
        TEST_METHOD(camerasNameTheirSensor)
        {
            for (const auto& [sensor, name] : SensorNames)
            {
                const auto scene = readOk(R"({"camera": {"sensor": ")" + std::string{name} + R"("}})");
                Assert::IsTrue(scene.camera.sensor == sensor, L"by its name", LINE_INFO());
                Assert::IsFalse(scene.camera.palette.has_value(), L"the device's palette", LINE_INFO());
                Assert::IsFalse(scene.camera.automaticGain, L"no gain", LINE_INFO());
                Assert::IsTrue(sensorNamed(name) == sensor, L"the name's sensor", LINE_INFO());
            }
            Assert::IsFalse(sensorNamed("retina").has_value(), L"no sensor", LINE_INFO());
            const auto shown = readOk(R"({"camera": {"palette": "black-hot", "automaticGain": true}})");
            Assert::IsTrue(shown.camera.palette == raytracer::color::Palette::BlackHot, L"palette", LINE_INFO());
            Assert::IsTrue(shown.camera.automaticGain, L"gain", LINE_INFO());
        }

        TEST_METHOD(dielectricsDefaultToGlass)
        {
            const auto scene = readOk(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric"}}]})");
            Assert::AreEqual(OneHalf<Float>(), scene.objects[0].material.ior, L"ior", LINE_INFO());
        }

        TEST_METHOD(subsurfaceMaterialsKeepTheirScattering)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"color":
                {"srgb": "#ff8040"}, "distance": 0.09}, "channels": {"subsurface": 0.5}}}, {"form": "sphere",
                "material": {"type": "subsurface", "scattering": {"distance": 0}}}, {"form": "sphere", "material":
                {"type": "subsurface", "scattering": {"color": {"linear-srgb": [1, 0.5, 0.25]}}}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::IsTrue(material.type == MaterialType::Subsurface, L"type", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.09), material.scatteringDistance, L"distance", LINE_INFO());
            Assert::IsTrue(material.scatteringTint.space == ColorSpace::SRGB, L"the tint as picked", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(128) / static_cast<Float>(255), material.scatteringTint.values[1],
                             L"green", LINE_INFO());
            Assert::IsTrue(material.channelOverride(MaterialChannel::Subsurface).has_value(), L"override", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), scene.objects[1].material.scatteringDistance, L"none", LINE_INFO());
            Assert::IsTrue(scene.objects[1].material.scatteringTint == Color{}, L"a white tint by default",
                           LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), scene.objects[2].material.scatteringDistance,
                             L"the default distance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), scene.objects[2].material.scatteringTint.values[2], L"blue",
                             LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(
                text.find("\"scattering\": {\"color\": {\"srgb\": \"#ff8040\"}, \"distance\": 0.09}")
                != std::string::npos, wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(
                text.find("\"scattering\": {\"color\": {\"linear-srgb\": [1, 1, 1]}, \"distance\": 0}")
                != std::string::npos, wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        // The deprecated form, mean free paths per channel: the largest is the distance, their shares of it the tint
        TEST_METHOD(readsScatteringLengthsAsADistanceAndATint)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": [0.045, 0.09, 0.02]}},
                {"form": "sphere", "material": {"type": "subsurface", "scattering": 0.25}},
                {"form": "sphere", "material": {"type": "subsurface", "scattering": 0}},
                {"form": "sphere", "material": {"type": "subsurface", "scattering": [0, 0, 0]}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(0.09), material.scatteringDistance, L"the largest", LINE_INFO());
            Assert::IsTrue(material.scatteringTint.space == ColorSpace::LinearSRGB, L"linear sRGB", LINE_INFO());
            Assert::AreEqual(Half<Float>(), material.scatteringTint.values[0], static_cast<Float>(1e-6), L"red",
                             LINE_INFO());
            Assert::AreEqual(One<Float>(), material.scatteringTint.values[1], L"green", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.02 / 0.09), material.scatteringTint.values[2],
                             static_cast<Float>(1e-6), L"blue", LINE_INFO());
            // the same mean free paths
            Assert::AreEqual(static_cast<Float>(0.045), material.scatteringLengths()[0], static_cast<Float>(1e-7),
                             L"red's path", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.02), material.scatteringLengths()[2], static_cast<Float>(1e-7),
                             L"blue's path", LINE_INFO());

            Assert::AreEqual(static_cast<Float>(0.25), scene.objects[1].material.scatteringDistance, L"one for all",
                             LINE_INFO());
            Assert::IsTrue(scene.objects[1].material.scatteringTint == Color{}, L"white", LINE_INFO());
            for (const auto index : {2, 3})
            {
                Assert::AreEqual(Zero<Float>(), scene.objects[index].material.scatteringDistance, L"none",
                                 LINE_INFO());
                Assert::IsTrue(scene.objects[index].material.scatteringTint == Color{}, L"a white tint", LINE_INFO());
            }
            // written in the new form
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(
                text.find("\"scattering\": {\"color\": {\"linear-srgb\": [1, 1, 1]}, \"distance\": 0.25}")
                != std::string::npos, wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
        }

        TEST_METHOD(dielectricsKeepTheirAbsorption)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"color":
                {"hsv": [200, 0.5, 1]}, "distance": 0.5}}}, {"form": "sphere", "material": {"type": "dielectric"}},
                {"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": 3}}},
                {"form": "sphere", "material": {"type": "dielectric", "absorption": {"color": {"srgb": "#80c0ff"}}}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::AreEqual(Half<Float>(), material.absorptionDistance, L"distance", LINE_INFO());
            Assert::IsTrue(material.absorptionColor.space == ColorSpace::HSV, L"the colour as picked", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(200), material.absorptionColor.values[0], L"hue", LINE_INFO());
            // without the key: clear glass
            Assert::IsTrue(scene.objects[1].material.absorptionColor == Color{}, L"white by default", LINE_INFO());
            Assert::AreEqual(One<Float>(), scene.objects[1].material.absorptionDistance, L"the default distance",
                             LINE_INFO());
            Assert::IsFalse(scene.objects[1].material.absorbs(), L"clear", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), scene.objects[2].material.absorptionDistance, L"only a distance",
                             LINE_INFO());
            Assert::AreEqual(One<Float>(), scene.objects[3].material.absorptionDistance, L"only a colour",
                             LINE_INFO());
            Assert::IsTrue(scene.objects[3].material.absorbs(), L"it absorbs", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(
                text.find("\"absorption\": {\"color\": {\"hsv\": [200, 0.5, 1]}, \"distance\": 0.5}")
                != std::string::npos, wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(
                text.find("\"absorption\": {\"color\": {\"srgb\": \"#80c0ff\"}, \"distance\": 1}")
                != std::string::npos, wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        // The deprecated form, absorption lengths per channel: the largest is the distance, after which white light
        // has the colour exp(-distance / length)
        TEST_METHOD(readsAbsorptionLengthsAsAColourAtADistance)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": 10}},
                {"form": "sphere", "material": {"type": "dielectric", "absorption": [0.9, 0.35, 0.1]}},
                {"form": "sphere", "material": {"type": "dielectric", "absorption": [1, 0, 2]}},
                {"form": "sphere", "material": {"type": "dielectric", "absorption": 0}}]})"
            );
            const auto tolerance = static_cast<Float>(1e-6);
            const auto& grey = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(10), grey.absorptionDistance, L"the length", LINE_INFO());
            Assert::IsTrue(grey.absorptionColor.space == ColorSpace::LinearSRGB, L"linear sRGB", LINE_INFO());
            for (auto channel = 0; channel < 3; ++channel)
            {
                Assert::AreEqual(static_cast<Float>(std::exp(-1.0)), grey.absorptionColor.values[channel], tolerance,
                                 L"1/e after it", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(10), grey.absorptionLengths()[channel], static_cast<Float>(1e-4),
                                 L"the same length", LINE_INFO());
            }

            const auto& amber = scene.objects[1].material;
            Assert::AreEqual(static_cast<Float>(0.9), amber.absorptionDistance, L"the largest", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(std::exp(-1.0)), amber.absorptionColor.values[0], tolerance, L"red",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(std::exp(-0.9 / 0.35)), amber.absorptionColor.values[1], tolerance,
                             L"green", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(std::exp(-9.0)), amber.absorptionColor.values[2], tolerance, L"blue",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.35), amber.absorptionLengths()[1], static_cast<Float>(1e-5),
                             L"green's length", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), amber.absorptionLengths()[2], static_cast<Float>(1e-5),
                             L"blue's length", LINE_INFO());

            const auto& partly = scene.objects[2].material;
            Assert::AreEqual(Two<Float>(), partly.absorptionDistance, L"the largest of them", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(std::exp(-2.0)), partly.absorptionColor.values[0], tolerance, L"red",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), partly.absorptionColor.values[1], L"a length of 0: black", LINE_INFO());

            const auto& opaque = scene.objects[3].material;
            Assert::AreEqual(One<Float>(), opaque.absorptionDistance, L"a distance above 0", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), opaque.absorptionColor.values[2], L"black", LINE_INFO());

            // written in the new form
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"absorption\": 10") == std::string::npos, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find("\"distance\": 10") != std::string::npos, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
        }

        TEST_METHOD(rejectsAbsorptionAndScatteringOutOfRange)
        {
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": 0}}}]})",
                "objects[0].material.absorption.distance: expected a number above 0"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"distance": -2}}}]})",
                "objects[0].material.absorption.distance: expected a number above 0"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"length": 1}}}]})",
                "objects[0].material.absorption: unknown key 'length' (expected 'color' or 'distance')"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": {"color": 1}}}]})",
                "objects[0].material.absorption.color: expected an object"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "absorption": "clear"}}]})",
                "objects[0].material.absorption: expected"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"distance": -0.1}}}]})",
                "objects[0].material.scattering.distance: expected a number of at least 0"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "scattering": {"tint": 1}}}]})",
                "objects[0].material.scattering: unknown key 'tint' (expected 'color' or 'distance')"
            );
        }

        TEST_METHOD(plasticsKeepTheirMetalness)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "plastic", "metalness": 0.35, "channels":
                {"metalness": {"texture": "orm.png", "linear": true, "channel": "blue"}}}},
                {"form": "sphere", "material": {"type": "plastic"}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(0.35), material.metalness, L"metalness", LINE_INFO());
            const auto& channel = material.channelOverride(MaterialChannel::Metalness);
            Assert::IsTrue(channel.has_value() && channel->kind == ChannelKind::Texture, L"an image", LINE_INFO());
            Assert::IsTrue(channel->imageChannel == raytracer::ImageChannel::Blue && channel->linear, L"its blue",
                           LINE_INFO());
            Assert::AreEqual(Zero<Float>(), scene.objects[1].material.metalness, L"the default", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"metalness\": 0.35") != std::string::npos, L"written", LINE_INFO());
            Assert::AreEqual(text.find("\"metalness\""), text.find("\"metalness\": 0.35"), L"where it isn't 0",
                             LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
        }

        TEST_METHOD(materialsKeepTheirColourBeyondTheVisible)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "matte", "beyondVisible":
                {"nearInfrared": 0.65, "ultraviolet": 0.05}}},
                {"form": "sphere", "material": {"type": "dielectric", "beyondVisible":
                {"spectrum": {"start": 350, "step": 325, "values": [0, 0.25, 1]}}}},
                {"form": "sphere", "material": {"type": "matte"}}]})"
            );
            const auto& levels = scene.objects[0].material.beyondVisible;
            Assert::IsTrue(levels.nearInfrared == static_cast<Float>(0.65), L"near infrared", LINE_INFO());
            Assert::IsTrue(levels.ultraviolet == static_cast<Float>(0.05), L"ultraviolet", LINE_INFO());
            const auto& measured = scene.objects[1].material.beyondVisible;
            Assert::IsTrue(
                measured.spectrum && measured.spectrum->values.size() == ASizeT{3}, L"a spectrum", LINE_INFO()
            );
            Assert::IsTrue(scene.objects[2].material.beyondVisible.empty(), L"none", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::IsTrue(text.find("\"beyondVisible\": {\"nearInfrared\": 0.65, \"ultraviolet\": 0.05}")
                               != std::string::npos, L"written", LINE_INFO());
        }

        // The device around the sensor: its own values, none written that are usual ones, nor one that the sensor
        // hasn't
        TEST_METHOD(scenesKeepTheirDevice)
        {
            const auto usual = readOk(R"({"camera": {"sensor": "thermal", "device": {}}})");
            Assert::IsTrue(usual.camera.device == DeviceModel{}, L"a usual one", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(usual)) == usual, L"read back", LINE_INFO());
            const auto thermal =
                readOk(R"({"camera": {"sensor": "thermal", "device": {"pixels": 160, "noise": 80.5}}})");
            Assert::IsTrue(
                thermal.camera.device
                    == DeviceModel{.pixels = static_cast<Float>(160), .noise = static_cast<Float>(80.5)},
                L"a thermal camera's", LINE_INFO()
            );
            Assert::IsTrue(readOk(writeSceneJson(thermal)) == thermal, L"read back", LINE_INFO());
            auto tube = readOk(
                R"({"camera": {"sensor": "intensifier-3", "device": {"signalToNoise": 12, "resolution": 36,
                "haloDiameter": 1.5, "exposureTime": 0.02, "roundWindow": false}}})"
            );
            Assert::IsTrue(
                tube.camera.device == DeviceModel{
                    static_cast<Float>(12), static_cast<Float>(36), OneHalf<Float>(), static_cast<Float>(0.02), false
                },
                L"an intensifier's", LINE_INFO()
            );
            Assert::IsTrue(readOk(writeSceneJson(tube)) == tube, L"read back", LINE_INFO());
            tube.camera.sensor = raytracer::spectral::Sensor::Silicon;
            Assert::IsTrue(
                writeSceneJson(tube).find("device") == std::string::npos, L"none of another sensor", LINE_INFO()
            );
        }

        // What a thermal camera sees: the air and the sky, the objects', materials' and lights' heat, the camera's
        // range
        TEST_METHOD(scenesKeepTheirTemperatures)
        {
            const auto scene = readOk(
                R"({"camera": {"sensor": "thermal", "temperatureRange": [18, 38.5]}, "heat": {"air": 5, "sky": -35},
                "lights": [{"type": "sphere", "temperature": 120}, {"type": "sphere"},
                {"type": "spot", "temperature": 80}],
                "objects": [{"form": "sphere", "temperature": 37, "material": {"type": "metal", "heat":
                {"emissivity": 0.1}}},
                {"form": "sphere", "temperature": {"value": 28, "pattern": {"texture": "checker"}, "span": 6},
                "material": {"type": "metal", "heat": {"refractionIndex": 4}}},
                {"form": "sphere", "temperature": {"pattern": {"noise": "perlin"}}},
                {"form": "sphere"}]})"
            );
            const auto range = Float2(static_cast<Float>(18), static_cast<Float>(38.5));
            Assert::IsTrue(
                scene.camera.temperatureRange && allTrue(*scene.camera.temperatureRange == range),
                L"the range", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(5), scene.heat.air, L"air", LINE_INFO());
            Assert::IsTrue(scene.heat.sky == static_cast<Float>(-35), L"sky", LINE_INFO());
            Assert::IsTrue(scene.lights[0].temperature == static_cast<Float>(120), L"a light's", LINE_INFO());
            Assert::IsFalse(scene.lights[1].temperature.has_value(), L"by its power", LINE_INFO());
            const auto& objects = scene.objects;
            Assert::IsTrue(objects[0].temperature.celsius == static_cast<Float>(37), L"an object's", LINE_INFO());
            Assert::IsTrue(objects[0].material.heat.emissivity == static_cast<Float>(0.1), L"emissivity", LINE_INFO());
            Assert::IsTrue(objects[1].temperature.pattern.has_value(), L"a pattern", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(6), objects[1].temperature.span, L"its span", LINE_INFO());
            Assert::IsTrue(
                objects[1].material.heat.refractionIndex == static_cast<Float>(4), L"heat passes", LINE_INFO()
            );
            Assert::IsFalse(objects[2].temperature.celsius.has_value(), L"the air's, with a pattern", LINE_INFO());
            Assert::IsTrue(objects[3].temperature == TemperatureModel{}, L"the air's", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            Assert::IsTrue(text.find("\"temperature\": 37") != std::string::npos, L"a number alone", LINE_INFO());
            const auto cold = writeSceneJson(SceneModel{});
            Assert::IsTrue(cold.find("heat") == std::string::npos, L"defaults left out", LINE_INFO());
        }

        // What warms a scene and what cools it: the wind, the light's power, the lamps' efficacy, heat that passes a
        // surface, a material's own temperature, the fog's droplets
        TEST_METHOD(scenesKeepWhatWarmsThem)
        {
            const auto scene = readOk(
                R"({"heat": {"wind": 2.5, "whiteIlluminance": 80},
                "lights": [{"type": "point", "efficacy": 0.3}, {"type": "sphere", "efficacy": 90}],
                "objects": [{"form": "sphere", "temperature": {"value": 60, "conductance": 20}, "material":
                {"type": "emissive", "heat": {"efficacy": 12, "temperature": {"value": 5, "span": 3, "pattern":
                {"texture": "checker"}}}}}, {"form": "sphere", "material": {"heat": {"temperature": 7}}}],
                "fog": [{"dropletSize": 1.5}, {}]})"
            );
            Assert::AreEqual(static_cast<Float>(2.5), scene.heat.wind, L"wind", LINE_INFO());
            Assert::IsTrue(scene.heat.whiteIlluminance == static_cast<Float>(80), L"lux", LINE_INFO());
            Assert::IsTrue(scene.lights[0].efficacy == static_cast<Float>(0.3), L"a candle", LINE_INFO());
            Assert::IsTrue(scene.lights[1].efficacy == static_cast<Float>(90), L"an LED", LINE_INFO());
            const auto& cup = scene.objects[0];
            Assert::IsTrue(cup.temperature.conductance == static_cast<Float>(20), L"conductance", LINE_INFO());
            Assert::IsTrue(cup.material.heat.efficacy == static_cast<Float>(12), L"what glows", LINE_INFO());
            const auto& own = cup.material.heat.temperature;
            Assert::IsTrue(own && own->celsius == static_cast<Float>(5) && own->pattern, L"a material's", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), own->span, L"its span", LINE_INFO());
            const auto& other = scene.objects[1].material.heat.temperature;
            Assert::IsTrue(other && other->celsius == static_cast<Float>(7), L"a number alone", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), scene.fogs[0].dropletSize, L"droplets", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), scene.fogs[1].dropletSize, L"the default", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        // What takes up heat and keeps it: the substances, the air's day and its vapour, how large the scene is
        TEST_METHOD(scenesKeepWhatTheyAreMadeOf)
        {
            const auto scene = readOk(
                R"({"heat": {"unitsPerMeter": 100, "dailyRange": 12, "humidity": 80, "pressure": 0},
                "objects": [
                {"form": "sphere", "material": {"heat": {"substance": "stainless-steel", "thickness": 1.5}}},
                {"form": "sphere", "material": {"heat": {"thickness": 0}}}, {"form": "sphere"}]})"
            );
            Assert::AreEqual(static_cast<Float>(100), scene.heat.unitsPerMeter, L"centimetres", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(12), scene.heat.dailyRange, L"the day", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(80), scene.heat.humidity, L"humid", LINE_INFO());
            Assert::IsTrue(scene.heat.pressure == Zero<Float>(), L"a vacuum", LINE_INFO());
            const auto& pan = scene.objects[0].material.heat;
            Assert::IsTrue(pan.substance == Substance::StainlessSteel, L"steel", LINE_INFO());
            Assert::IsTrue(pan.thickness == static_cast<Float>(1.5), L"a sheet", LINE_INFO());
            Assert::IsTrue(scene.objects[1].material.heat.thickness == Zero<Float>(), L"solid", LINE_INFO());
            Assert::IsFalse(scene.objects[2].material.heat.substance.has_value(), L"its type's", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            Assert::IsTrue(writeSceneJson(SceneModel{}).find("heat") == std::string::npos, L"defaults left out",
                           LINE_INFO());

            // every substance by a name of its own
            for (auto index = 0; index <= static_cast<int>(Substance::Gold); ++index)
            {
                auto one = SceneModel{};
                one.objects.emplace_back().material.heat.substance = static_cast<Substance>(index);
                Assert::IsTrue(readOk(writeSceneJson(one)) == one, L"read back", LINE_INFO());
            }
        }

        TEST_METHOD(translucentMaterialsKeepTheirTranslucency)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "disc", "material": {"type": "translucent", "color": {"srgb": "#408020"},
                "translucency": 0.7, "channels": {"translucency": {"texture": "checker"}}}},
                {"form": "disc", "material": {"type": "translucent"}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::IsTrue(material.type == MaterialType::Translucent, L"type", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.7), material.translucency, L"translucency", LINE_INFO());
            Assert::IsTrue(material.channelOverride(MaterialChannel::Translucency).has_value(), L"override",
                           LINE_INFO());
            Assert::IsTrue(material.channelOverride(MaterialChannel::Translucency)->kind == ChannelKind::Texture,
                           L"a texture", LINE_INFO());
            Assert::AreEqual(Half<Float>(), scene.objects[1].material.translucency, L"the default", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"type\": \"translucent\"") != std::string::npos, L"type written", LINE_INFO());
            Assert::IsTrue(text.find("\"translucency\": 0.7") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        TEST_METHOD(translucentMaterialsKeepTheirTransmittedColourAndSheen)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "disc", "material": {"type": "translucent", "color": {"srgb": "#204010"},
                "transmitted": {"spectrum": {"start": 400, "step": 100, "values": [0.1, 0.3, 0.2]}}, "sheen": 0.04,
                "roughness": 0.4}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::IsTrue(material.twoSided(), L"two-sided", LINE_INFO());
            Assert::IsTrue(material.transmitted->space == ColorSpace::Spectrum, L"a spectrum", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.04), material.sheen, L"sheen", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), material.roughness, L"roughness", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"transmitted\"") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(text.find("\"sheen\": 0.04") != std::string::npos, L"sheen written", LINE_INFO());
            Assert::IsTrue(text.find("\"roughness\": 0.4") != std::string::npos, L"roughness written", LINE_INFO());
            Assert::IsTrue(text.find("\"translucency\"") == std::string::npos, L"no share beside it", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            assertError(R"({"objects": [{"form": "disc", "material": {"type": "translucent", "sheen": 1.5}}]})",
                        "objects[0].material.sheen: expected a number from 0 to 1");
        }

        TEST_METHOD(dielectricsKeepTheirFilm)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "ior": 1,
                "film": {"ior": 1.35, "thickness": 420}, "channels": {"film": {"texture": "checker"}}}},
                {"form": "sphere", "material": {"type": "dielectric"}},
                {"form": "sphere", "material": {"type": "dielectric", "film": {"thickness": 300}}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(420), material.filmThickness, L"thickness", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.35), material.filmIor, L"index", LINE_INFO());
            Assert::IsTrue(material.channelOverride(MaterialChannel::Film)->kind == ChannelKind::Texture,
                           L"a texture", LINE_INFO());
            Assert::IsFalse(scene.objects[1].material.filmed(), L"none by default", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.33), scene.objects[2].material.filmIor, L"water", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"thickness\": 420") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "film": {"thickness": -1}}}]})",
                "objects[0].material.film.thickness: expected a number of at least 0"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "film": {"index": 1.4}}}]})",
                "objects[0].material.film: unknown key 'index' (expected 'ior' or 'thickness')"
            );
        }

        TEST_METHOD(textureChannelsKeepTheirImageChannel)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "plastic", "channels": {
                "roughness": {"texture": "orm", "linear": true, "channel": "green"},
                "specular": {"texture": "orm", "channel": "blue", "wrap": "clamp"},
                "diffusion": {"product": [{"texture": "orm", "channel": "red"}, 0.5]},
                "emittance": {"texture": "glow", "channel": "color"},
                "reflectance": {"texture": "marble"}}}}]})"
            );
            const auto& material = scene.objects[0].material;
            const auto channel = [&](const MaterialChannel which)
            {
                const auto& found = material.channelOverride(which);
                Assert::IsTrue(found.has_value(), L"the override", LINE_INFO());
                return *found;
            };
            const auto roughness = channel(MaterialChannel::Roughness);
            Assert::IsTrue(roughness.kind == ChannelKind::Texture, L"a texture", LINE_INFO());
            Assert::AreEqual(std::string{"orm"}, roughness.texture, L"its image", LINE_INFO());
            Assert::IsTrue(roughness.linear, L"linear", LINE_INFO());
            Assert::IsTrue(roughness.imageChannel == raytracer::ImageChannel::Green, L"green", LINE_INFO());
            const auto specular = channel(MaterialChannel::Specular);
            Assert::IsTrue(specular.imageChannel == raytracer::ImageChannel::Blue, L"blue", LINE_INFO());
            Assert::IsTrue(specular.wrap == raytracer::TextureWrap::Clamp, L"with its wrap", LINE_INFO());
            const auto diffusion = channel(MaterialChannel::Diffusion);
            Assert::IsTrue(diffusion.kind == ChannelKind::Product, L"a product", LINE_INFO());
            Assert::IsTrue(
                diffusion.factors.at(0).imageChannel == raytracer::ImageChannel::Red, L"red, of a factor",
                LINE_INFO()
            );
            Assert::IsTrue(
                channel(MaterialChannel::Emittance).imageChannel == raytracer::ImageChannel::All,
                L"\"color\": all of them", LINE_INFO()
            );
            Assert::IsTrue(
                channel(MaterialChannel::Reflectance).imageChannel == raytracer::ImageChannel::All,
                L"all of them by default", LINE_INFO()
            );

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find(R"("channel": "green")") != std::string::npos, L"green written", LINE_INFO());
            Assert::IsTrue(text.find(R"("channel": "blue")") != std::string::npos, L"blue written", LINE_INFO());
            Assert::IsTrue(text.find(R"("channel": "red")") != std::string::npos, L"red written", LINE_INFO());
            Assert::IsTrue(text.find(R"("channel": "color")") == std::string::npos, L"the colour isn't written",
                           LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());

            // an edit of the model alone reads back too
            auto edited = scene;
            edited.objects[0].material.channelOverride(MaterialChannel::Roughness)->imageChannel =
                raytracer::ImageChannel::Red;
            Assert::IsTrue(edited != scene, L"another scene", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(edited)) == edited, L"read back", LINE_INFO());
        }

        TEST_METHOD(wavesAreReadAndWritten)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "plane", "material": {"type": "dielectric", "channels": {"bump": {"waves":
                {"wind": 8, "direction": 30, "fetch": 250, "time": 1.5, "seed": 7}}}}},
                {"form": "plane", "material": {"channels": {"bump": {"waves": {}}}}}]})"
            );
            const auto& channel = scene.objects[0].material.channelOverride(MaterialChannel::Bump);
            Assert::IsTrue(channel && channel->kind == ChannelKind::Waves, L"waves", LINE_INFO());
            const auto& waves = channel->waves;
            Assert::AreEqual(static_cast<Float>(8), waves.wind, L"wind", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(30), waves.direction, L"direction", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(250), waves.fetch.value(), L"fetch", LINE_INFO());
            Assert::AreEqual(OneHalf<Float>(), waves.time, L"time", LINE_INFO());
            Assert::AreEqual(7, waves.seed, L"seed", LINE_INFO());
            Assert::IsTrue(
                scene.objects[1].material.channelOverride(MaterialChannel::Bump) == ChannelModel::wavesOf({}),
                L"the defaults: the open sea", LINE_INFO()
            );
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        TEST_METHOD(bumpsAndSolidNoiseAreReadAndWritten)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "matte", "bumpHeight": 0.02}},
                {"form": "sphere", "material": {"type": "dielectric", "bumpHeight": -0.4, "channels": {
                "bump": {"solidNoise": {"size": [1, 6, 1.5], "shape": "ridged", "octaves": 7, "detail": 0.6,
                "seed": 5, "tubeRadius": 0.25}}}}},
                {"form": "sphere", "material": {"type": "metal", "bumpHeight": 0.1, "channels": {
                "bump": {"texture": "marble"}, "roughness": {"solidNoise": {"size": 0.25}}}}},
                {"form": "sphere"}]})"
            );
            const auto& noisy = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(0.02), noisy.bumpHeight, L"a height", LINE_INFO());
            Assert::IsFalse(noisy.channelOverride(MaterialChannel::Bump).has_value(), L"the type's", LINE_INFO());
            Assert::IsTrue(
                noisy.bumpy()
                && noisy.effectiveChannel(MaterialChannel::Bump) == ChannelModel::solidNoiseOf(SolidNoiseModel{}),
                L"a noise by default", LINE_INFO()
            );
            const auto& glass = scene.objects[1].material;
            Assert::AreEqual(static_cast<Float>(-0.4), glass.bumpHeight, L"hollows", LINE_INFO());
            const auto& channel = glass.channelOverride(MaterialChannel::Bump);
            Assert::IsTrue(channel && channel->kind == ChannelKind::SolidNoise, L"a solid noise", LINE_INFO());
            const auto& noise = channel->solidNoise;
            Assert::IsTrue(
                allTrue(noise.size == Float3(One<Float>(), static_cast<Float>(6), OneHalf<Float>())), L"its sizes",
                LINE_INFO()
            );
            Assert::IsTrue(noise.shape == raytracer::NoiseShape::Ridged, L"ridges", LINE_INFO());
            Assert::AreEqual(7, noise.octaves, L"octaves", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), noise.detail, L"detail", LINE_INFO());
            Assert::AreEqual(5, noise.seed, L"seed", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), noise.tubeRadius.value(), L"along branches", LINE_INFO());
            const auto& metal = scene.objects[2].material;
            Assert::IsTrue(
                metal.channelOverride(MaterialChannel::Bump) == ChannelModel::image("marble"), L"an image as bumps",
                LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(metal.channelOverride(MaterialChannel::Roughness)->solidNoise.size
                        == Float3(static_cast<Float>(0.25))),
                L"one size for all, in another channel", LINE_INFO()
            );
            Assert::IsFalse(
                metal.channelOverride(MaterialChannel::Roughness)->solidNoise.tubeRadius.has_value(),
                L"along the axes", LINE_INFO()
            );
            Assert::IsFalse(scene.objects[3].material.bumpy(), L"none", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find(R"("size": 0.25)") != std::string::npos, L"one number", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());

            const auto wrong = [](const std::string& noise, const std::string& error)
            {
                assertError(
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"bump": {"solidNoise": )" + noise
                    + "}}}}]}", ("objects[0].material.channels.bump.solidNoise" + error).c_str()
                );
            };
            wrong(R"({"size": 0})", ".size: expected sizes above 0");
            wrong(R"({"size": [1, -1, 1]})", ".size: expected sizes above 0");
            wrong(R"({"octaves": 9})", ".octaves: expected a whole number from 1 to 8");
            wrong(R"({"detail": 1.5})", ".detail: expected a number from 0 to 1");
            wrong(R"({"tubeRadius": 0})", ".tubeRadius: expected a number above 0");
            wrong(R"({"shape": "rough"})", ".shape: unknown value 'rough'");
            wrong(R"({"height": 1})", ": unknown key 'height'");
        }

        TEST_METHOD(layersKeepTheirPlaces)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": [
                {"channel": {"srgb": "#806040"}},
                {"channel": {"noise": "perlin", "octaves": 3}, "slope": [0, 35], "slopeBlend": 10, "cover": 0.6,
                "patchSize": 2.5, "patchSoftness": 0.4, "seed": 9},
                {"channel": 0.9, "height": [12, null], "heightBlend": 3},
                {"channel": {"layers": [{"channel": 0.1}, {"channel": 0.2, "height": [null, 0]}]}, "height": [-3, -1]}
                ]}}}}]})"
            );
            const auto& channel = scene.objects[0].material.channelOverride(MaterialChannel::Diffusion);
            Assert::IsTrue(channel.has_value() && channel->kind == ChannelKind::Layers, L"layers", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, channel->layers.size(), L"four", LINE_INFO());
            Assert::IsTrue(channel->layers[0].place == LayerPlaceModel{}, L"the lowest everywhere", LINE_INFO());
            const auto& patches = channel->layers[1];
            Assert::IsTrue(patches.kind == ChannelKind::Noise && patches.octaves == 3, L"a channel", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(35), patches.place.steepest, L"up to a slope", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), patches.place.slopeBlend, L"its blend", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), patches.place.cover, L"its cover", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.5), patches.place.patchSize, L"patches", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), patches.place.patchSoftness, L"their softness", LINE_INFO());
            Assert::AreEqual(9, patches.place.seed, L"their seed", LINE_INFO());
            const auto& snow = channel->layers[2].place;
            Assert::IsTrue(snow.lowest == static_cast<Float>(12) && !snow.highest, L"from a height", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), snow.heightBlend, L"its blend", LINE_INFO());
            Assert::IsTrue(channel->layers[3].kind == ChannelKind::Layers, L"layers within a layer", LINE_INFO());
            Assert::IsTrue(channel->layers[3].place.highest == NegativeOne<Float>(), L"with a place", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find(R"("height": [12, null])") != std::string::npos, L"no limit", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        TEST_METHOD(landscapesKeepTheirPlants)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "landscape", "plants": [
                {"name": "spruces", "form": {"type": "tree", "seed": 4, "branches": [{"count": 9}]},
                "material": {"color": {"srgb": "#806040"}}, "materials": {"leaves": {"type": "translucent"}},
                "seed": 3, "variants": 5, "dead": 0.15, "density": 0.2, "spacing": 2.5, "size": [0.5, 1.5], "height": [0.1, null],
                "slope": [5, 60]},
                {"form": "sphere", "size": 0.25}], "storm": {"speed": 21, "direction": 30, "yearsAgo": 4}},
                {"form": "tree", "placement": {"anchor": "ground"}}]})"
            );
            const auto& plants = scene.objects[0].plants;
            Assert::AreEqual(ASizeT{2}, plants.size(), L"two kinds", LINE_INFO());
            const auto& spruces = plants[0];
            Assert::AreEqual(std::string{"spruces"}, spruces.name, L"name", LINE_INFO());
            Assert::IsTrue(spruces.plant.form.kind == FormKind::Tree, L"a tree", LINE_INFO());
            Assert::AreEqual(4, spruces.plant.form.tree.seed, L"its seed", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, spruces.plant.form.tree.branches.size(), L"the levels given", LINE_INFO());
            Assert::IsTrue(spruces.plant.form.tree.leaves == TreeLeavesModel{}, L"the usual leaves", LINE_INFO());
            Assert::AreEqual(std::string{"leaves"}, spruces.plant.meshMaterials.at(0).name, L"leaves", LINE_INFO());
            Assert::IsTrue(spruces.seed == 3 && spruces.variants == 5, L"seed and variants", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), spruces.dead, L"dead ones", LINE_INFO());
            const StormModel storm{static_cast<Float>(21), static_cast<Float>(30), static_cast<Float>(4)};
            Assert::IsTrue(scene.objects[0].storm == storm, L"a storm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.2), spruces.density, L"density", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.5), spruces.spacing, L"spacing", LINE_INFO());
            Assert::AreEqual(Half<Float>(), spruces.leastSize, L"least", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), spruces.mostSize, L"most", LINE_INFO());
            Assert::IsTrue(spruces.lowest == static_cast<Float>(0.1) && !spruces.highest, L"height", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(5), spruces.flattest, L"flattest", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(60), spruces.steepest, L"steepest", LINE_INFO());
            Assert::IsTrue(
                plants[1].leastSize == static_cast<Float>(0.25) && plants[1].mostSize == plants[1].leastSize,
                L"one size", LINE_INFO()
            );
            Assert::IsTrue(scene.objects[1].placement.anchor == Anchor::Ground, L"on the ground", LINE_INFO());
            Assert::IsTrue(scene.objects[1].form == FormModel::of(FormKind::Tree), L"the usual tree", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        TEST_METHOD(treesKeepTheirCondition)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": {"type": "tree", "condition": {"shade": 0.4, "yearsDead": 3, "yearsToRot": 25,
                "drought": 0.15, "mossYears": 0, "fungi": 7, "storm": {"speed": 30}, "anchorage": 90, "strength": 63}}}, {"form": {"type": "tree",
                "condition": {}}}]})"
            );
            const auto& condition = scene.objects[0].form.tree.condition;
            Assert::AreEqual(static_cast<Float>(0.4), condition.shade, L"shade", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), condition.drought, L"drought", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), condition.mossYears, L"no moss", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(7), condition.fungi, L"fungi", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), condition.yearsDead, L"years dead", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(25), condition.yearsToRot, L"years to rot", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(30), condition.storm.speed, L"a storm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(270), condition.storm.direction, L"from the west", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(90), condition.anchorage, L"anchorage", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(63), condition.strength, L"strength", LINE_INFO());
            Assert::IsTrue(scene.objects[1].form == FormModel::of(FormKind::Tree), L"the usual one", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
        }

        TEST_METHOD(treesKeepTheirKind)
        {
            // without levels it is a trunk alone, which isn't the default
            auto bare = FormModel::of(FormKind::Tree);
            bare.tree.branches.clear();
            SceneModel scene;
            scene.objects.emplace_back().form = bare;
            for (const auto preset : {TreePreset::Broadleaf, TreePreset::Conifer, TreePreset::Birch, TreePreset::Bush,
                                      TreePreset::Fern, TreePreset::Grass})
            {
                const auto plant = treePreset(preset);
                auto& object = scene.objects.emplace_back();
                object.form = plant.form;
                object.material = plant.material;
                object.meshMaterials = plant.meshMaterials;
            }
            const auto text = writeSceneJson(scene);
            const auto read = readOk(text);
            for (auto i = Zero<ASizeT>(); i < scene.objects.size(); ++i)
            {
                Assert::IsTrue(read.objects[i] == scene.objects[i], wide(text).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(rejectsLayersThatDontFit)
        {
            const auto wrong = [](const std::string& layers, const char* const error)
            {
                assertError(
                    R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"layers": )" + layers
                    + "}}}}]}", error
                );
            };
            wrong("[]", "objects[0].material.channels.diffusion.layers: expected a layer at least");
            wrong(R"([{"channel": 1, "cover": 0.5}])", "layers[0]: unknown key 'cover' (expected 'channel')");
            wrong(R"([{"channel": 1}, {"cover": 0.5}])", "layers[1]: expected the layer's 'channel'");
            wrong(R"([{"channel": 1}, {"channel": 0, "height": [1]}])", "layers[1].height: expected the lowest and");
            wrong(R"([{"channel": 1}, {"channel": 0, "height": [1, "x"]}])", "layers[1].height: expected a number");
            wrong(R"([{"channel": 1}, {"channel": 0, "slope": [0, 190]}])", "layers[1].slope: expected the flattest");
            wrong(R"([{"channel": 1}, {"channel": 0, "cover": 2}])", "layers[1].cover: expected a number from 0 to 1");
            wrong(R"([{"channel": 1}, {"channel": 0, "patchSize": -1}])", "patchSize: expected a number of at least 0");
        }

        TEST_METHOD(rejectsImageChannelsItDoesntKnow)
        {
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": "alpha"}}}}]})",
                "channel: unknown value 'alpha'"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": "Green"}}}}]})",
                "channel: unknown value 'Green'"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"texture": "orm", "channel": 1}}}}]})",
                "objects[0].material.channels.roughness.channel: expected"
            );
            // a channel of an image alone
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"channels": {"roughness": {"noise": "perlin", "channel": "red"}}}}]})",
                "unknown key 'channel'"
            );
        }

        TEST_METHOD(metalsKeepTheirMeasuredMetal)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "metal", "metal": "gold", "roughness": 0.1}},
                {"form": "sphere", "material": {"type": "metal", "color": {"srgb": "#c0c0c0"}}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::IsTrue(material.metal == raytracer::spectral::Metal::Au, L"gold", LINE_INFO());
            Assert::IsFalse(scene.objects[1].material.metal.has_value(), L"by its colour", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"metal\": \"gold\"") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            for (const auto* name : {"copper", "aluminium", "iron", "silver"})
            {
                const auto read = readOk(
                    std::string(R"({"objects": [{"form": "sphere", "material": {"type": "metal", "metal": ")") + name
                    + R"("}}]})"
                );
                Assert::IsTrue(read.objects[0].material.metal.has_value(), L"a measured metal", LINE_INFO());
            }
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "metal", "metal": "brass"}}]})",
                "objects[0].material.metal: unknown value 'brass'"
            );
        }

        TEST_METHOD(dielectricsKeepTheirGlassAndAbbeNumber)
        {
            // a glass without an ior has its own index there, written without it; an ior beside a glass is kept
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "glass": "sf11"}},
                {"form": "sphere", "material": {"type": "dielectric", "ior": 1.6, "abbeNumber": 36}},
                {"form": "sphere", "material": {"type": "dielectric", "ior": 1.6, "glass": "diamond"}}]})"
            );
            const auto& flint = scene.objects[0].material;
            Assert::IsTrue(flint.glass == raytracer::spectral::Glass::SF11, L"SF11", LINE_INFO());
            Assert::AreEqual(
                raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::SF11), flint.ior, L"its index",
                LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(36), scene.objects[1].material.abbeNumber, L"Abbe", LINE_INFO());
            Assert::IsFalse(scene.objects[1].material.glass.has_value(), L"no glass", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.6), scene.objects[2].material.ior, L"the ior kept", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"glass\": \"sf11\"") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(text.find("\"abbeNumber\": 36") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(readOk(text)), L"written the same again", LINE_INFO());
            for (const auto* name : {"bk7", "f2", "water"})
            {
                const auto read = readOk(
                    std::string(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "glass": ")")
                    + name + R"("}}]})"
                );
                Assert::IsTrue(read.objects[0].material.glass.has_value(), L"a named glass", LINE_INFO());
            }
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "glass": "quartz"}}]})",
                "objects[0].material.glass: unknown value 'quartz'"
            );
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "abbeNumber": 0}}]})",
                "objects[0].material.abbeNumber: expected a number above 0"
            );
            // below the least the ior allows, an index of the visible range would fall below 0
            assertError(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "abbeNumber": 0.1}}]})",
                std::format(
                    "objects[0].material.abbeNumber: expected a number above {:g} for the ior {:g}",
                    raytracer::spectral::Dispersion::leastAbbeNumber(OneHalf<Float>()), OneHalf<Float>()
                )
            );
            Assert::AreEqual(
                static_cast<Float>(0.3),
                readOk(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "abbeNumber": 0.3}}]})")
                    .objects[0].material.abbeNumber,
                L"above it", LINE_INFO()
            );
        }

        TEST_METHOD(scatteringMaterialsKeepTheirMethodAndAnisotropy)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "subsurface", "method": "randomWalk",
                "anisotropy": -0.35}}, {"form": "sphere", "material": {"type": "subsurface", "method": "profile",
                "anisotropy": 0}}, {"form": "sphere", "material": {"type": "plastic", "method": "randomWalk",
                "anisotropy": 0.9, "channels": {"subsurface": 0.5}}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::IsTrue(material.subsurfaceMethod == ScatteringMethod::RandomWalk, L"method", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-0.35), material.anisotropy, L"anisotropy", LINE_INFO());
            Assert::IsTrue(scene.objects[1].material.subsurfaceMethod == ScatteringMethod::Profile, L"the profile",
                           LINE_INFO());
            Assert::IsTrue(readOk(R"({"objects": [{"form": "sphere", "material": {"type": "subsurface"}}]})")
                               .objects[0].material == scene.objects[1].material, L"the defaults", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"method\": \"randomWalk\"") != std::string::npos, L"method written",
                           LINE_INFO());
            Assert::IsTrue(text.find("\"anisotropy\": -0.35") != std::string::npos, L"anisotropy written",
                           LINE_INFO());
            Assert::IsTrue(text.find("\"profile\"") == std::string::npos, L"the default left out", LINE_INFO());
            Assert::IsTrue(text.find("\"anisotropy\": 0,") == std::string::npos
                           && text.find("\"anisotropy\": 0}") == std::string::npos, L"0 left out", LINE_INFO());
            // an overridden subsurface channel scatters by them too
            Assert::IsTrue(text.find("\"anisotropy\": 0.9") != std::string::npos, L"the override's", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
        }

        TEST_METHOD(dielectricsKeepTheirCloudiness)
        {
            const auto scene = readOk(
                R"({"objects": [{"form": "sphere", "material": {"type": "dielectric", "cloudiness": 0.6,
                "color": {"linear-srgb": [0.9, 0.8, 0.7]}, "scattering": 0.05, "method": "randomWalk",
                "anisotropy": 0.8}}, {"form": "sphere", "material": {"type": "dielectric"}}]})"
            );
            const auto& material = scene.objects[0].material;
            Assert::AreEqual(static_cast<Float>(0.6), material.cloudiness, L"cloudiness", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.05), material.scatteringDistance, L"scattering", LINE_INFO());
            Assert::IsTrue(material.subsurfaceMethod == ScatteringMethod::RandomWalk, L"method", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.8), material.anisotropy, L"anisotropy", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), scene.objects[1].material.cloudiness, L"clear by default", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"cloudiness\": 0.6") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(text.find("\"distance\": 0.05") != std::string::npos, L"its scattering", LINE_INFO());
            Assert::IsTrue(text.find("\"linear-srgb\": [0.9, 0.8, 0.7]") != std::string::npos, L"its colour",
                           LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());
            // clear glass is written without colour, cloudiness, scattering or absorption
            const auto clear = writeSceneJson(
                readOk(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric"}}]})")
            );
            const auto clearMaterial = clear.substr(clear.find("\"material\""));
            for (const auto* key :
                 {"cloudiness", "scattering", "color", "method", "anisotropy", "translucency", "absorption", "film"})
            {
                Assert::IsTrue(clearMaterial.find(key) == std::string::npos, wide(key).c_str(), LINE_INFO());
            }
        }

        // An emissive material's and a colour background's brightness, written where they aren't 1 (a material's only
        // where it is emissive)
        TEST_METHOD(emissiveMaterialsAndColourBackgroundsKeepTheirBrightness)
        {
            const auto scene = readOk(
                R"({"background": {"color": {"lamp": "F11"}, "brightness": 0.25},
                "objects": [{"form": "sphere", "material": {"type": "emissive", "color": {"band": {"peak": 589}},
                "brightness": 3}}, {"form": "sphere", "material": {"type": "emissive"}}]})"
            );
            Assert::AreEqual(static_cast<Float>(0.25), scene.background.brightness, L"the background's", LINE_INFO());
            Assert::IsTrue(scene.background.color == Color::ofLamp(raytracer::spectral::Lamp::F11), L"its lamp",
                           LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), scene.objects[0].material.brightness, L"the material's",
                             LINE_INFO());
            Assert::AreEqual(One<Float>(), scene.objects[1].material.brightness, L"1 by default", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(text.find("\"brightness\": 0.25") != std::string::npos, L"written", LINE_INFO());
            Assert::IsTrue(text.find("\"brightness\": 3") != std::string::npos, L"written too", LINE_INFO());
            Assert::IsTrue(readOk(text) == scene, L"read back", LINE_INFO());

            // left out at 1, and for a material that isn't emissive
            auto matte = scene;
            matte.background.brightness = One<Float>();
            matte.objects[0].material.type = MaterialType::Matte;
            const auto written = writeSceneJson(matte);
            Assert::IsTrue(written.find(R"("background": {"color": {"lamp": "F11"}})") != std::string::npos,
                           L"the background's left out", LINE_INFO());
            Assert::IsTrue(written.substr(written.find("\"objects\"")).find("brightness") == std::string::npos,
                           L"the materials' left out", LINE_INFO());
        }

        TEST_METHOD(writingAndReadingKeepsTheModel)
        {
            const auto scene = richScene();
            const auto text = writeSceneJson(scene);
            const auto read = readOk(text);
            Assert::IsTrue(read == scene, wide(text).c_str(), LINE_INFO());
            Assert::AreEqual(text, writeSceneJson(read), L"written the same again", LINE_INFO());
            Assert::IsTrue(text.find("\"#ff8000\"") != std::string::npos, L"8-bit sRGB as hex", LINE_INFO());
            Assert::IsTrue(text.find("0.6528131") != std::string::npos, L"floats at their shortest", LINE_INFO());
        }

        TEST_METHOD(rejectsNumbersThatAFloatDoesntHold)
        {
            assertError(R"({"lights": [{"type": "point", "brightness": 1e999}]})", "lights[0].brightness");
            assertError(R"({"lights": [{"type": "point", "brightness": -1e999}]})", "lights[0].brightness");
            assertError(R"({"objects": [{"form": "sphere", "placement": {"translation": [0, 1e999, 0]}}]})",
                        "objects[0].placement.translation");
        }

        // A colour that is to be a spectrum before one is chosen is black, in the file too
        TEST_METHOD(aSpectrumWithoutATableIsWrittenAsBlack)
        {
            SceneModel scene;
            scene.lights.emplace_back();
            scene.lights[0].color.space = ColorSpace::Spectrum;
            const auto read = readOk(writeSceneJson(scene));
            Assert::IsTrue(
                allTrue(toLinearSRGB(read.lights.at(0).color) == Zero<Float3>()), L"black", LINE_INFO()
            );
        }

        // Another material's glass gives it its index, which no Abbe number spreads
        TEST_METHOD(onlyADielectricKeepsItsGlass)
        {
            const auto scene = readOk(R"({"objects": [
                {"form": "sphere", "material": {"type": "plastic", "glass": "sf11"}},
                {"form": "sphere", "material": {"type": "dielectric", "glass": "sf11"}}]})");
            const auto index = raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::SF11);
            Assert::IsFalse(scene.objects[0].material.glass.has_value(), L"plastic", LINE_INFO());
            Assert::AreEqual(index, scene.objects[0].material.ior, L"its index", LINE_INFO());
            Assert::IsTrue(scene.objects[1].material.glass == raytracer::spectral::Glass::SF11, L"glass", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(scene)) == scene, L"round trip", LINE_INFO());
        }

        TEST_METHOD(formsRoundTripAndNameTheirKindAloneByDefault)
        {
            SceneModel scene;
            for (const auto& form : plainAndChangedForms())
            {
                scene.objects.emplace_back().form = form;
            }
            const auto text = writeSceneJson(scene);
            const auto read = readOk(text);
            for (auto i = Zero<ASizeT>(); i < scene.objects.size(); ++i)
            {
                Assert::IsTrue(read.objects[i].form == scene.objects[i].form, wide(text).c_str(), LINE_INFO());
            }
            Assert::IsTrue(text.find(R"("form": "capped-torus")") != std::string::npos, L"its name alone", LINE_INFO());
            const auto cube = readOk(R"({"objects": [{"form": {"type": "round-box", "size": 1}}]})");
            Assert::AreEqual(One<Float>(), cube.objects[0].form.size[2], L"one size for all sides", LINE_INFO());
        }

        TEST_METHOD(lightsKeepTheirImagesAndHoneycomb)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "box", "texture": {"faces": {"-y": "test_card", "+x": "sky.hdr"}}, "honeycomb": 40},
                {"type": "box", "texture": {"faces": {"+z": "test_card"}, "mode": "filter"}},
                {"type": "disc", "texture": {"image": "test_card"}, "honeycomb": 25.5},
                {"type": "tube", "texture": {"image": "marble", "mode": "filter"}},
                {"type": "box", "texture": {"faces": {}}}]})");
            Assert::AreEqual(
                std::string{"test_card"}, scene.lights[0].texture.faces[2], L"the face at -y", LINE_INFO()
            );
            Assert::AreEqual(std::string{"sky.hdr"}, scene.lights[0].texture.faces[1], L"the one at +x", LINE_INFO());
            Assert::IsTrue(scene.lights[0].texture.faces[0].empty(), L"none at -x", LINE_INFO());
            Assert::IsTrue(scene.lights[0].texture.mode == LightTextureMode::Distribute, L"the default", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(40), scene.lights[0].honeycomb, L"its honeycomb", LINE_INFO());
            Assert::IsTrue(scene.lights[1].texture.mode == LightTextureMode::Filter, L"a slide", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), scene.lights[1].honeycomb, L"no honeycomb", LINE_INFO());
            Assert::AreEqual(std::string{"test_card"}, scene.lights[2].texture.image, L"a disc's image", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(25.5), scene.lights[2].honeycomb, L"a disc's honeycomb", LINE_INFO());
            Assert::AreEqual(std::string{"marble"}, scene.lights[3].texture.image, L"a tube's image", LINE_INFO());
            Assert::IsTrue(scene.lights[4].texture == LightTextureModel{}, L"no faces, no images", LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::AreEqual(writeSceneJson(readOk(text)), text, L"the same text again", LINE_INFO());
            Assert::IsTrue(
                text.find(R"("texture": {"faces": {"+x": "sky.hdr", "-y": "test_card"}})") != std::string::npos,
                wide(text).c_str(), LINE_INFO()
            );
            Assert::IsTrue(text.find(R"("texture": {"image": "marble", "mode": "filter"})") != std::string::npos,
                           wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("honeycomb": 25.5)") != std::string::npos, wide(text).c_str(), LINE_INFO());

            // a turned image and a tube's honeycomb
            auto turned = scene;
            turned.lights[3].texture.rotation = static_cast<Float>(45);
            turned.lights[3].honeycomb = static_cast<Float>(20);
            turned.lights[0].texture.rotation = static_cast<Float>(90);
            const auto turnedText = writeSceneJson(turned);
            Assert::IsTrue(readOk(turnedText) == turned, wide(turnedText).c_str(), LINE_INFO());
            Assert::IsTrue(turnedText.find(R"("mode": "filter", "rotation": 45})") != std::string::npos,
                           wide(turnedText).c_str(), LINE_INFO());
            Assert::IsTrue(turnedText.find(R"("honeycomb": 20)") != std::string::npos, wide(turnedText).c_str(),
                           LINE_INFO());

            // a form light's image
            const auto onForm = readOk(R"({"lights": [
                {"type": "form", "form": "torus", "texture": {"image": "marble", "rotation": 90}}]})");
            Assert::AreEqual(std::string{"marble"}, onForm.lights[0].texture.image, L"a form's image", LINE_INFO());
            const auto onFormText = writeSceneJson(onForm);
            Assert::IsTrue(readOk(onFormText) == onForm, wide(onFormText).c_str(), LINE_INFO());
            Assert::IsTrue(onFormText.find(R"("texture": {"image": "marble", "rotation": 90})") != std::string::npos,
                           wide(onFormText).c_str(), LINE_INFO());
            assertError(R"({"lights": [{"type": "form", "form": "torus", "honeycomb": 30}]})",
                        "lights[0]: unknown key 'honeycomb'");

            // a model's images or honeycomb of another light type aren't written
            auto point = SceneModel{};
            point.lights.emplace_back();
            point.lights[0].texture.image = "test_card";
            point.lights[0].texture.faces[3] = "test_card";
            point.lights[0].honeycomb = static_cast<Float>(30);
            const auto plain = writeSceneJson(point);
            Assert::IsTrue(plain.find("texture") == std::string::npos && plain.find("honeycomb") == std::string::npos,
                           wide(plain).c_str(), LINE_INFO());
        }

        TEST_METHOD(lightsKeepTheirFalloff)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "box", "falloff": 1}, {"type": "disc", "falloff": 1.5}, {"type": "tube", "falloff": 2},
                {"type": "form", "form": "torus", "falloff": 0.5}, {"type": "disc", "falloff": 0},
                {"type": "tube"}]})");
            const Float expected[] = {One<Float>(), static_cast<Float>(1.5), Two<Float>(), Half<Float>(), Zero<Float>(),
                                      Zero<Float>()};
            for (auto index = Zero<ASizeT>(); index < scene.lights.size(); ++index)
            {
                Assert::AreEqual(expected[index], scene.lights[index].falloff, L"its falloff", LINE_INFO());
            }
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("falloff": 1.5)") != std::string::npos, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("falloff": 0})") == std::string::npos, L"0 isn't written", LINE_INFO());
            assertError(R"({"lights": [{"type": "sphere", "falloff": 1}]})", "lights[0]: unknown key 'falloff'");

            // another light type's isn't written
            auto point = SceneModel{};
            point.lights.emplace_back();
            point.lights[0].falloff = One<Float>();
            Assert::IsTrue(writeSceneJson(point).find("falloff") == std::string::npos, L"a point's", LINE_INFO());
        }

        TEST_METHOD(photometricLightsKeepTheirOpening)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "photometric", "profile": "panel"},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "profile"}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "profile", "scale": 100}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "rectangle", "size": [1.2, 0.3]}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "ellipse", "size": 0.4}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "ellipse"}},
                {"type": "photometric", "profile": "panel",
                 "opening": {"shape": "rectangle", "size": [1.2, 0.3], "height": 0.1}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "ellipsoid", "size": 0.4}},
                {"type": "photometric", "profile": "panel",
                 "opening": {"shape": "ellipsoid", "size": 0.4, "height": 0.6}}]})");
            Assert::AreEqual(Zero<Float>(), scene.lights[3].opening.height, L"flat without a height", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), scene.lights[6].opening.height, L"a box's height", LINE_INFO());
            Assert::IsTrue(scene.lights[7].opening.kind == PhotometricOpeningKind::Ellipsoid, L"an ellipsoid",
                           LINE_INFO());
            Assert::AreEqual(PhotometricOpeningModel{}.size[0], scene.lights[7].opening.height,
                             L"its default height", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), scene.lights[8].opening.height, L"a spheroid's", LINE_INFO());
            assertError(
                R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "height": -1}}]})",
                "lights[0].opening.height: expected"
            );
            assertError(
                R"({"lights": [{"type": "photometric", "opening": {"shape": "ellipsoid", "height": 0}}]})",
                "lights[0].opening.height: expected"
            );
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "height": 1}}]})",
                        "lights[0].opening: unknown key 'height'");
            // a glow, of any opening
            const auto glowing = readOk(R"({"lights": [
                {"type": "photometric", "profile": "panel", "opening": {"shape": "profile", "glow": 0.05}},
                {"type": "photometric", "profile": "panel", "opening": {"shape": "ellipsoid", "glow": 2}}]})");
            Assert::AreEqual(static_cast<Float>(0.05), glowing.lights[0].opening.glow, L"its glow", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), scene.lights[3].opening.glow, L"none by default", LINE_INFO());
            const auto glowingText = writeSceneJson(glowing);
            Assert::IsTrue(readOk(glowingText) == glowing, wide(glowingText).c_str(), LINE_INFO());
            Assert::IsTrue(glowingText.find(R"("glow": 0.05)") != std::string::npos, wide(glowingText).c_str(),
                           LINE_INFO());
            assertError(
                R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "glow": -1}}]})",
                "lights[0].opening.glow: expected"
            );
            Assert::IsTrue(scene.lights[0].opening == PhotometricOpeningModel{}, L"a point without one", LINE_INFO());
            Assert::IsTrue(scene.lights[1].opening.kind == PhotometricOpeningKind::Profile, L"the file's", LINE_INFO());
            Assert::AreEqual(One<Float>(), scene.lights[1].opening.scale, L"in metres", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100), scene.lights[2].opening.scale, L"in centimetres", LINE_INFO());
            Assert::IsTrue(scene.lights[3].opening.kind == PhotometricOpeningKind::Rectangle, L"a rectangle",
                           LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.2), scene.lights[3].opening.size[0], L"along u", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), scene.lights[3].opening.size[1], L"along v", LINE_INFO());
            Assert::IsTrue(scene.lights[4].opening.kind == PhotometricOpeningKind::Ellipse, L"an ellipse", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), scene.lights[4].opening.size[1], L"one size for both",
                             LINE_INFO());
            Assert::AreEqual(PhotometricOpeningModel{}.size[0], scene.lights[5].opening.size[0], L"the default size",
                             LINE_INFO());

            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("opening": {"shape": "profile"})") != std::string::npos,
                           L"no scale of 1", LINE_INFO());
            Assert::IsTrue(text.find(R"("scale": 100)") != std::string::npos, L"another scale", LINE_INFO());
            Assert::IsTrue(text.find(R"("size": [1.2, 0.3])") != std::string::npos, L"its size", LINE_INFO());
            const auto point = writeSceneJson(readOk(R"({"lights": [{"type": "photometric", "profile": "panel"}]})"));
            Assert::IsTrue(point.find("opening") == std::string::npos, L"none for a point", LINE_INFO());

            assertError(R"({"lights": [{"type": "photometric", "opening": {"size": 1}}]})",
                        "lights[0].opening: missing key 'shape'");
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "disc"}}]})",
                        "lights[0].opening.shape: unknown value 'disc'");
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "rectangle", "size": [1, 0]}}]})",
                        "lights[0].opening.size: expected sizes above 0");
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "scale": 0}}]})",
                        "lights[0].opening.scale: expected");
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "profile", "size": 1}}]})",
                        "lights[0].opening: unknown key 'size'");
            assertError(R"({"lights": [{"type": "photometric", "opening": {"shape": "ellipse", "scale": 2}}]})",
                        "lights[0].opening: unknown key 'scale'");
            assertError(R"({"lights": [{"type": "point", "opening": {"shape": "profile"}}]})",
                        "unknown key 'opening'");
        }

        TEST_METHOD(formLightsNameTheirFormAndScale)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "form", "form": "torus", "scale": 0.5},
                {"type": "form", "form": {"type": "capsule", "radius": 0.1}, "scale": [1, 2, 3]}]})");
            Assert::IsTrue(scene.lights[0].form == FormModel::of(FormKind::Torus), L"a torus", LINE_INFO());
            Assert::AreEqual(Half<Float>(), scene.lights[0].scale[2], L"one scale for all axes", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), scene.lights[1].form.radius, L"its parameter", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), scene.lights[1].scale[2], L"one per axis", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("form": "torus")") != std::string::npos, L"its name alone", LINE_INFO());
            Assert::IsTrue(text.find(R"("scale": 0.5)") != std::string::npos, L"its scale alone", LINE_INFO());

            // CSG forms too, with their operands
            const auto combined = readOk(R"({"lights": [
                {"type": "form", "form": "csg"},
                {"type": "form", "form": {"type": "csg-layer",
                                          "cutouts": [{"form": "sphere", "placement": {"scale": 0.5}}]}}]})");
            Assert::IsTrue(combined.lights[0].form == FormModel::of(FormKind::CSG), L"a CSG form", LINE_INFO());
            Assert::IsTrue(combined.lights[1].form.kind == FormKind::CSGLayer, L"a CSG layer", LINE_INFO());
            Assert::IsTrue(readOk(writeSceneJson(combined)) == combined, L"and back", LINE_INFO());
        }

        TEST_METHOD(writesShortValuesOnOneLine)
        {
            const auto text = writeSceneJson(richScene());
            Assert::IsTrue(text.find(R"("color": {"blackbody": 4000})") != std::string::npos, wide(text).c_str(),
                           LINE_INFO());
            for (auto start = Zero<ASizeT>(); start < text.size();)
            {
                const auto end = text.find('\n', start);
                Assert::IsTrue(end - start <= 120 || text.find("description", start) < end, L"line width",
                               LINE_INFO());
                start = end + 1;
            }
        }
    };
}
