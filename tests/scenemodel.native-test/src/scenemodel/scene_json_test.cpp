#include "scenemodel_tests.h"

#include "changed_forms.h"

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
            scene.camera = {Float3(1.f, 1.5f, 4.f), Float3(0.f, 0.5f, 0.f), 35.f};
            scene.background.kind = BackgroundKind::Environment;
            scene.background.texture = "sky";
            scene.background.projection = raytracer::EnvironmentProjection::AllSkyFisheye;
            scene.background.horizonRadius = 0.43f;
            scene.ambient = {Color::blackbody(4000.f), 0.05f};

            LightModel box;
            box.name = "softbox";
            box.description = "a note";
            box.type = LightType::Box;
            box.position = Float3(1.8f, 2.2f, 2.f);
            box.size = Float3(2.4f, 0.04f, 1.6f);
            box.rotation = Float3(49.2f, 33.7f, 0.f);
            box.emittingFaces = LightModel::faceBit(1, false) | LightModel::faceBit(0, true);
            box.color = {ColorSpace::SRGB, Float3(1.f, Float{128.f} / Float{255.f}, 0.f)};
            box.brightness = static_cast<Float>(0.6528131);
            scene.lights.push_back(box);
            LightModel sun;
            sun.type = LightType::Directional;
            sun.direction = Float3(-2.5f, 3.f, 3.f);
            sun.angularRadius = 0.27f;
            sun.color = Color::illuminant(ColorSpace::D65);
            sun.brightness = 0.45f;
            sun.anchor = Float3(1.f, 2.f, -0.5f);
            scene.lights.push_back(sun);
            LightModel sphere;
            sphere.name = "sphere";
            sphere.type = LightType::Sphere;
            sphere.radius = 0.12f;
            sphere.color = {ColorSpace::XyY, Float3(0.4f, 0.4f, 1.f)};
            scene.lights.push_back(sphere);
            LightModel point;
            point.name = "point";
            point.color = {ColorSpace::HSV, Float3(30.f, 0.5f, 1.f)};
            scene.lights.push_back(point);
            LightModel spot;
            spot.name = "spot";
            spot.type = LightType::Spot;
            spot.position = Float3(0.5f, 2.5f, 1.f);
            spot.target = Float3(0.f, 0.f, -0.5f);
            spot.roll = 15.f;
            // a rectangle's radius and a disc's size aren't written: they read back as SpotModel's defaults
            spot.spot.emitter = {SpotOutlineShape::Rectangle, static_cast<Float>(0.02), Float2(0.1f, 0.05f)};
            spot.spot.shutter = {SpotOutlineShape::Disc, 0.08f, Float2(static_cast<Float>(0.2))};
            spot.spot.length = 0.3f;
            spot.spot.filter = SpotFilter::Honeycomb;
            spot.spot.cutoffAngle = 25.f;
            spot.spot.housing = true;
            spot.spot.barnDoors = SpotBarnDoorsModel{Float2(0.3f, 0.15f), 0.12f};
            spot.spot.tilt = Float2(12.5f, -7.f);
            scene.lights.push_back(spot);
            LightModel profile = spot;
            profile.name = "profile";
            profile.spot.focus = 4.5f;
            profile.spot.tilt = {};
            profile.spot.barnDoors.reset();
            profile.spot.gel = Color::linearSRGB(0.9f, 0.3f, 0.1f);
            profile.spot.gobo = SpotGoboModel{"window", GoboPlane::Shutter, 12.f};
            profile.spot.reflector = Color::linearSRGB(0.9f, 0.9f, 0.85f);
            LightModel disc;
            disc.name = "disc";
            disc.type = LightType::Disc;
            disc.position = Float3(0.f, 1.5f, 0.f);
            disc.rotation = Float3(180.f, 0.f, 0.f);
            disc.radius = 0.3f;
            disc.twoSided = true;
            scene.lights.push_back(disc);
            LightModel tube;
            tube.name = "tube";
            tube.type = LightType::Tube;
            tube.position = Float3(0.5f, 1.f, -0.2f);
            tube.rotation = Float3(0.f, 0.f, 90.f);
            tube.radius = 0.02f;
            tube.length = 1.2f;
            scene.lights.push_back(tube);
            LightModel ring;
            ring.name = "ring";
            ring.type = LightType::Form;
            ring.position = Float3(0.5f, 1.f, -0.2f);
            ring.rotation = Float3(90.f, 0.f, 15.f);
            ring.form = FormModel::of(FormKind::CappedTorus);
            ring.form.angle = 300.f;
            ring.scale = Float3(0.5f, 0.5f, 0.25f);
            scene.lights.push_back(ring);
            LightModel photometric;
            photometric.name = "photometric";
            photometric.type = LightType::Photometric;
            photometric.position = Float3(0.f, 2.f, 1.f);
            photometric.target = Float3(0.f, 0.f, -1.f);
            photometric.roll = 30.f;
            photometric.profile = "batwing";
            scene.lights.push_back(photometric);
            scene.lights.push_back(profile);
            LightModel honeycomb;
            honeycomb.type = LightType::Spot;
            honeycomb.spot.filter = SpotFilter::Honeycomb;
            scene.lights.push_back(honeycomb);

            ObjectModel teapot;
            teapot.name = "teapot";
            teapot.form = {FormKind::Mesh, raytracer::BoxTextureMapping::PerFace, "teapot", 0.6f};
            teapot.placement = {
                Float3(1.f, 1.f, 1.f), Float3(0.f, -30.f, 0.f), Float3(0.96f, -0.28f, -1.2f), Anchor::Bottom
            };
            teapot.material.type = MaterialType::Dielectric;
            teapot.material.ior = 1.5f;
            teapot.material.roughness = 0.05f;
            teapot.material.absorption = Float3(0.9f, 0.35f, 0.1f);
            scene.objects.push_back(teapot);

            ObjectModel box2;
            box2.name = "noisy box";
            box2.form = {FormKind::Box, raytracer::BoxTextureMapping::Spherical, "", 0.f};
            box2.placement.scale = Float3(0.35f, 0.6f, 0.35f);
            box2.material.type = MaterialType::Plastic;
            box2.material.color = {ColorSpace::XYZ, Float3(0.2f, 0.3f, 0.4f)};
            box2.material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product(
                {ChannelModel::image("marble"), ChannelModel::constant(Color::linearSRGB(0.4f, 0.6f, 1.f))}
            );
            auto noise = ChannelModel::noiseOf(NoiseKind::Simplex, 8);
            noise.seed = 7;
            box2.material.channelOverride(MaterialChannel::Roughness) = noise;
            auto earth = ChannelModel::image("earth");
            earth.linear = true;
            earth.wrap = raytracer::TextureWrap::ClampV;
            box2.material.channelOverride(MaterialChannel::Specular) = earth;
            box2.material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            box2.textureTransform = {Float2(0.5f, 2.f), 30.f, Float2(0.1f, 0.2f)};
            scene.objects.push_back(box2);

            ObjectModel floor;
            floor.form.kind = FormKind::Plane;
            floor.material.type = MaterialType::Emissive;
            floor.material.color = Color::grey(0.f);
            scene.objects.push_back(floor);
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
            Assert::AreEqual(2.f, scene.lights[0].position[2], L"position", LINE_INFO());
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
                {"type": "point", "color": {"illuminant": "A"}}
            ]})");
            const auto& lights = scene.lights;
            Assert::IsTrue(lights[0].color.space == ColorSpace::SRGB, L"hex", LINE_INFO());
            Assert::AreEqual(128.f / 255.f, lights[0].color.values[1], 1e-6f, L"hex value", LINE_INFO());
            Assert::IsTrue(lights[2].color.space == ColorSpace::LinearSRGB, L"linear", LINE_INFO());
            Assert::IsTrue(lights[3].color.space == ColorSpace::XYZ, L"xyz", LINE_INFO());
            Assert::IsTrue(lights[4].color.space == ColorSpace::XyY, L"xyY", LINE_INFO());
            Assert::IsTrue(lights[5].color.space == ColorSpace::HSV, L"hsv", LINE_INFO());
            Assert::IsTrue(lights[6].color == Color::blackbody(3200.f), L"blackbody", LINE_INFO());
            Assert::IsTrue(lights[7].color.space == ColorSpace::IlluminantA, L"illuminant", LINE_INFO());
        }

        TEST_METHOD(reportsErrorsWithTheirPlace)
        {
            assertError("{", "not valid JSON");
            assertError(R"({"lights": [{"type": "point"}, {"type": "lamp"}]})", "lights[1].type: unknown value 'lamp'");
            assertError(R"({"objects": [{"form": "sphere", "colour": 1}]})", "objects[0]: unknown key 'colour'");
            assertError(R"({"objects": [{"name": "x"}]})", "objects[0]: missing key 'form'");
            assertError(R"({"lights": [{"type": "point", "color": {"rgb": [1, 1, 1]}}]})",
                        "lights[0].color.rgb: unknown colour space");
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
            assertError(R"({"objects": [{"form": {"type": "goursat", "hollowness": 1}}]})",
                        "objects[0].form.hollowness: expected a number from -1 to 0.9");
            assertError(R"({"objects": [{"form": "box", "placement": {"scale": [1, 0, 1]}}]})",
                        "objects[0].placement.scale: expected a scale other than 0");
            assertError(R"({"objects": [{"form": "sphere", "material": {"channels": {"diffusion": {"noise": "perlin", "octaves": 9}}}}]})",
                        "objects[0].material.channels.diffusion.octaves: expected a whole number from 1 to 8");
            assertError(R"({"camera": {"fieldOfView": 180}})",
                        "camera.fieldOfView: expected an angle above 0 and below 180");
            assertError(R"({"camera": {"target": [0, 0, 0]}})", "camera: unknown key 'target'");
        }

        TEST_METHOD(scenesWithoutCameraHaveTheStartCamera)
        {
            const auto scene = readOk(R"({"camera": {"position": [0, 1, 5]}})");
            Assert::AreEqual(5.f, scene.camera.position[2], L"position", LINE_INFO());
            Assert::IsTrue(allTrue(scene.camera.lookAt == Zero<Float3>()), L"looking at the origin", LINE_INFO());
            Assert::AreEqual(45.f, scene.camera.fieldOfView, L"field of view", LINE_INFO());
            Assert::IsTrue(readOk("{}").camera == CameraModel{}, L"the start camera", LINE_INFO());
            Assert::IsTrue(writeSceneJson(SceneModel{}).find("camera") == std::string::npos, L"left out", LINE_INFO());
        }

        TEST_METHOD(dielectricsDefaultToGlass)
        {
            const auto scene = readOk(R"({"objects": [{"form": "sphere", "material": {"type": "dielectric"}}]})");
            Assert::AreEqual(1.5f, scene.objects[0].material.ior, L"ior", LINE_INFO());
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
            Assert::AreEqual(1.f, cube.objects[0].form.size[2], L"one size for all sides", LINE_INFO());
        }

        TEST_METHOD(formLightsNameTheirFormAndScale)
        {
            const auto scene = readOk(R"({"lights": [
                {"type": "form", "form": "torus", "scale": 0.5},
                {"type": "form", "form": {"type": "capsule", "radius": 0.1}, "scale": [1, 2, 3]}]})");
            Assert::IsTrue(scene.lights[0].form == FormModel::of(FormKind::Torus), L"a torus", LINE_INFO());
            Assert::AreEqual(0.5f, scene.lights[0].scale[2], L"one scale for all axes", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), scene.lights[1].form.radius, L"its parameter", LINE_INFO());
            Assert::AreEqual(3.f, scene.lights[1].scale[2], L"one per axis", LINE_INFO());
            const auto text = writeSceneJson(scene);
            Assert::IsTrue(readOk(text) == scene, wide(text).c_str(), LINE_INFO());
            Assert::IsTrue(text.find(R"("form": "torus")") != std::string::npos, L"its name alone", LINE_INFO());
            Assert::IsTrue(text.find(R"("scale": 0.5)") != std::string::npos, L"its scale alone", LINE_INFO());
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
