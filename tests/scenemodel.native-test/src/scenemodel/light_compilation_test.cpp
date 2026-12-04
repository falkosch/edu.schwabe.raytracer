#include "scenemodel_tests.h"

#include "changed_forms.h"

#include <cmath>
#include <vector>

namespace scenemodel::test
{
    namespace
    {
        LightModel light(const LightType type)
        {
            LightModel model;
            model.type = type;
            model.position = Float3(1.f, 2.f, 3.f);
            model.color = Color::linearSRGB(1.f, 0.5f, 0.25f);
            model.brightness = 2.f;
            return model;
        }

        Float rgbLuminance(const Float4& rgb)
        {
            return luminance(convert<Float3>(rgb));
        }

        Float radians(const Float degrees)
        {
            return degrees * Pi<Float>() / 180.f;
        }
    }

    TEST_CLASS (LightCompilationTest)
    {
        public
        :
        TEST_METHOD(unitLuminanceColorKeepsTheChromaticity)
        {
            const auto unit = unitLuminanceColor(Color::linearSRGB(2.f, 1.f, 0.5f));
            Assert::AreEqual(1.f, luminance(unit), 1e-5f, L"luminance 1", LINE_INFO());
            Assert::AreEqual(2.f, unit[0] / unit[1], 1e-5f, L"ratios kept", LINE_INFO());
            const auto black = unitLuminanceColor(Color::grey(0.f));
            Assert::AreEqual(0.f, black[0] + black[1] + black[2], L"black stays black", LINE_INFO());
        }

        TEST_METHOD(emittingAreaSumsTheGlowingFaces)
        {
            const Float3 size{2.f, 3.f, 4.f};
            Assert::AreEqual(2.f * (12.f + 8.f + 6.f), emittingArea(size, LightModel::AllFaces), 1e-5f, L"all",
                             LINE_INFO());
            Assert::AreEqual(8.f, emittingArea(size, LightModel::faceBit(1, false)), 1e-5f, L"-y: x by z", LINE_INFO());
            Assert::AreEqual(0.f, emittingArea(size, 0u), L"none", LINE_INFO());
        }

        TEST_METHOD(pointLightEmitsPiTimesItsBrightness)
        {
            const auto info = compileLight(light(LightType::Point));
            Assert::IsTrue(info.kind == raytracer::EmitterKind::RGB, L"RGB kind", LINE_INFO());
            Assert::AreEqual(2.f * Pi<Float>(), rgbLuminance(info.emittance.rgb()), 1e-4f, L"intensity",
                             LINE_INFO());
            Assert::AreEqual(1.f, x(info.position), L"position", LINE_INFO());
            Assert::AreEqual(1.f, w(info.position), L"a point", LINE_INFO());
            Assert::IsFalse(info.isBox(), L"no box", LINE_INFO());
            Assert::IsFalse(info.isDirectional(), L"not directional", LINE_INFO());
        }

        TEST_METHOD(spectralColoursKeepTheirSpectrum)
        {
            auto model = light(LightType::Point);
            model.color = Color::blackbody(3000.f);
            const auto info = compileLight(model);
            const auto expected = raytracer::LightInfo::blackbody(3000.f, 2.f * Pi<Float>());
            Assert::IsTrue(info.kind == raytracer::EmitterKind::Blackbody, L"kind", LINE_INFO());
            Assert::AreEqual(3000.f, info.temperatureKelvin, L"temperature", LINE_INFO());
            Assert::AreEqual(expected.intensity, info.intensity, L"intensity", LINE_INFO());
            model.color = Color::illuminant(ColorSpace::IlluminantA);
            Assert::IsTrue(compileLight(model).kind == raytracer::EmitterKind::IlluminantA, L"A", LINE_INFO());
        }

        TEST_METHOD(sphereLightsGlowWithTheirIntensityOverTheirCrossSection)
        {
            auto model = light(LightType::Sphere);
            model.radius = 0.5f;
            const auto info = compileLight(model);
            Assert::AreEqual(0.5f, info.radius, L"radius", LINE_INFO());
            const auto intensity = rgbLuminance(info.emittance.rgb());
            Assert::AreEqual(intensity / (Pi<Float>() * 0.25f), rgbLuminance(emitterRadiance(model)), 1e-4f,
                             L"radiance", LINE_INFO());

            // resizing keeps the light: the same intensity, a dimmer glow
            model.radius = 1.f;
            Assert::AreEqual(intensity, rgbLuminance(compileLight(model).emittance.rgb()), 1e-4f,
                             L"intensity kept", LINE_INFO());
        }

        TEST_METHOD(boxLightsSpreadAPointLightsLightOverTheirFaces)
        {
            auto model = light(LightType::Box);
            model.size = Float3(2.f, 0.5f, 1.f);
            model.rotation = Float3(0.f, 0.f, 90.f);
            model.emittingFaces = LightModel::faceBit(1, false);
            const auto info = compileLight(model);
            Assert::IsTrue(info.isBox(), L"a box", LINE_INFO());
            Assert::AreEqual(1.f, x(info.halfExtents), L"half extents", LINE_INFO());
            Assert::AreEqual(0.25f, y(info.halfExtents), L"half extents", LINE_INFO());
            Assert::AreEqual(model.emittingFaces, info.emittingFaces, L"faces", LINE_INFO());
            // rotated by 90 degrees about z: the box's x axis along y
            const auto xAxis = info.orientation * OneX<Float4>();
            Assert::AreEqual(1.f, y(xAxis), 1e-6f, L"orientation", LINE_INFO());

            // the radiance times pi times the area is a point light's power, 4 pi times its intensity
            const auto radiance = rgbLuminance(info.emittance.rgb());
            const auto area = emittingArea(model.size, model.emittingFaces);
            Assert::AreEqual(4.f * Pi<Float>() * (Pi<Float>() * 2.f), Pi<Float>() * radiance * area, 1e-3f,
                             L"power", LINE_INFO());
            Assert::AreEqual(radiance, rgbLuminance(emitterRadiance(model)), 1e-4f, L"its glow", LINE_INFO());

            // resizing keeps the power
            model.size = Float3(4.f, 0.5f, 2.f);
            const auto resized = rgbLuminance(compileLight(model).emittance.rgb());
            Assert::AreEqual(radiance * area, resized * emittingArea(model.size, model.emittingFaces), 1e-3f,
                             L"power kept", LINE_INFO());
        }

        TEST_METHOD(directionalLightsNormalizeTheirDirection)
        {
            auto model = light(LightType::Directional);
            model.direction = Float3(0.f, 3.f, 4.f);
            model.angularRadius = 180.f;
            const auto info = compileLight(model);
            Assert::IsTrue(info.isDirectional(), L"directional", LINE_INFO());
            Assert::AreEqual(0.6f, y(info.direction), 1e-6f, L"normalized", LINE_INFO());
            Assert::AreEqual(Pi<Float>(), info.angularRadius, 1e-6f, L"radians", LINE_INFO());
            Assert::AreEqual(2.f * Pi<Float>(), rgbLuminance(info.emittance.rgb()), 1e-4f, L"irradiance",
                             LINE_INFO());
            Assert::AreEqual(0.f, rgbLuminance(emitterRadiance(model)), L"no glow", LINE_INFO());
        }

        TEST_METHOD(ambientRadianceIsItsBrightness)
        {
            const AmbientLightModel ambient{Color::linearSRGB(1.f, 0.f, 0.f), 0.5f};
            const auto radiance = ambientRadiance(ambient);
            Assert::AreEqual(0.5f, rgbLuminance(radiance), 1e-5f, L"luminance", LINE_INFO());
            Assert::AreEqual(0.f, y(radiance), L"red only", LINE_INFO());
        }

        TEST_METHOD(spotLightEmitsItsBrightnessOverItsEmittersArea)
        {
            auto model = light(LightType::Spot);
            model.target = Float3(1.f, 0.f, 3.f);
            model.spot.emitter = {SpotOutlineShape::Disc, 0.1f, Float2(0.2f, 0.2f)};
            const auto info = compileLight(model);
            Assert::IsTrue(info.isSpot(), L"a spot", LINE_INFO());
            Assert::IsFalse(info.isBox() || info.isDirectional() || info.radius > 0.f, L"nothing else", LINE_INFO());
            // its intensity along the axis, radiance times area, is a point light's of its brightness
            const auto area = Pi<Float>() * 0.01f;
            Assert::AreEqual(2.f * Pi<Float>(), rgbLuminance(info.emittance.rgb()) * area, 1e-3f, L"radiance",
                             LINE_INFO());
            Assert::AreEqual(2.f, y(info.position), L"the shutter's center", LINE_INFO());
            Assert::AreEqual(1.f, w(info.position), L"a point", LINE_INFO());
            Assert::AreEqual(0.f, length3(info.spot->axis + OneY<Float4>()), 1e-6f, L"aimed down", LINE_INFO());

            model.spot.emitter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.2f, 0.f)};
            Assert::AreEqual(2.f * Pi<Float>(), rgbLuminance(compileLight(model).emittance.rgb()), 1e-4f,
                             L"a point emitter's intensity", LINE_INFO());
        }

        TEST_METHOD(spotFrameAimsAtTheTargetLevelWithTheHorizonAndRolls)
        {
            auto model = light(LightType::Spot);
            model.position = Float3(0.f, 1.f, 0.f);
            model.target = Float3(0.f, 1.f, -2.f);
            auto spot = compileSpot(model);
            Assert::AreEqual(0.f, length3(spot.axis + OneZ<Float4>()), 1e-6f, L"towards the target", LINE_INFO());
            Assert::AreEqual(0.f, length3(spot.tangentU + OneX<Float4>()), 1e-6f, L"u level", LINE_INFO());
            Assert::AreEqual(0.f, length3(spot.tangentV - OneY<Float4>()), 1e-6f, L"v up", LINE_INFO());
            Assert::AreEqual(0.f, length3(cross3(spot.tangentU, spot.tangentV) - spot.axis), 1e-6f, L"u x v",
                             LINE_INFO());

            model.roll = 90.f;
            spot = compileSpot(model);
            Assert::AreEqual(0.f, length3(spot.tangentU - OneY<Float4>()), 1e-6f, L"u rolled up", LINE_INFO());
            Assert::AreEqual(0.f, length3(spot.tangentV - OneX<Float4>()), 1e-6f, L"v rolled", LINE_INFO());

            model.roll = 0.f;
            model.target = Float3(0.f, -1.f, 0.f);
            spot = compileSpot(model);
            Assert::AreEqual(0.f, length3(spot.tangentU + OneX<Float4>()), 1e-6f, L"straight down: u along -x",
                             LINE_INFO());
            model.target = model.position;
            Assert::AreEqual(0.f, length3(compileSpot(model).axis + OneY<Float4>()), 1e-6f, L"no target: down",
                             LINE_INFO());
        }

        TEST_METHOD(spotSizesAreHalved)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.2f, 0.1f)};
            model.spot.shutter = {SpotOutlineShape::Disc, 0.15f, Float2(1.f, 1.f)};
            model.spot.length = 0.3f;
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.emitterShape == raytracer::SpotShape::Rectangle, L"a rectangle", LINE_INFO());
            Assert::AreEqual(0.1f, x(spot.emitterHalfSize), L"half its u", LINE_INFO());
            Assert::AreEqual(0.05f, y(spot.emitterHalfSize), L"half its v", LINE_INFO());
            Assert::IsTrue(spot.shutterShape == raytracer::SpotShape::Disc, L"a disc", LINE_INFO());
            Assert::AreEqual(0.15f, x(spot.shutterHalfSize), L"its radius", LINE_INFO());
            Assert::AreEqual(0.3f, spot.length, L"length", LINE_INFO());
        }

        TEST_METHOD(spotLensFocusesTheEmittersOutlineAtItsFocus)
        {
            auto model = light(LightType::Spot);
            model.spot.length = 0.2f;
            Assert::AreEqual(0.f, compileSpot(model).lensPower, L"no lens", LINE_INFO());
            model.spot.focus = 2.f;
            // 1 / f = 1 / length + 1 / focus
            Assert::AreEqual(5.5f, compileSpot(model).lensPower, 1e-5f, L"its power", LINE_INFO());
            // tilted with the shutter, its distances count along its normal: the emitter's center length behind it
            // focuses at the focus along the axis
            model.spot.tilt = Float2(20.f, 0.f);
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.tilted(), L"tilted", LINE_INFO());
            Assert::AreEqual(5.5f / std::cos(radians(20.f)), spot.lensPower, 1e-4f, L"its power", LINE_INFO());
        }

        TEST_METHOD(spotBarnDoorsAreHalved)
        {
            auto model = light(LightType::Spot);
            Assert::IsFalse(compileSpot(model).hasBarnDoors(), L"none", LINE_INFO());
            model.spot.barnDoors = SpotBarnDoorsModel{Float2(0.3f, 0.2f), 0.1f};
            const auto spot = compileSpot(model);
            Assert::AreEqual(0.15f, x(spot.barnDoorHalfSize), 1e-6f, L"half its u", LINE_INFO());
            Assert::AreEqual(0.1f, y(spot.barnDoorHalfSize), 1e-6f, L"half its v", LINE_INFO());
            Assert::AreEqual(0.1f, spot.barnDoorDistance, L"its distance", LINE_INFO());
        }

        TEST_METHOD(spotTiltTurnsTheShutterInFrontOfTheEmitter)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.1f, 0.1f)};
            model.spot.shutter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.3f, 0.2f)};
            model.spot.length = 0.2f;
            model.spot.tilt = Float2(20.f, -10.f);
            const auto tilted = compileSpot(model).shutterTilt;
            const auto expected = Float4(std::cos(radians(20.f)), std::sin(radians(20.f)), std::cos(radians(-10.f)),
                                         std::sin(radians(-10.f)));
            Assert::AreEqual(0.f, length3(tilted - expected) + vectorization::abs(w(tilted) - w(expected)), 1e-6f,
                             L"as given", LINE_INFO());

            // too steep for the length: turned less, its corners in front of the emitter's plane
            model.spot.tilt = Float2(80.f, 0.f);
            const auto steep = compileSpot(model);
            Assert::IsTrue(steep.tilted(), L"still tilted", LINE_INFO());
            Assert::IsTrue(y(steep.shutterTilt) > 0.f && y(steep.shutterTilt) < std::sin(radians(80.f)), L"less",
                           LINE_INFO());
            for (const auto u : {-0.15f, 0.15f})
            {
                for (const auto v : {-0.1f, 0.1f})
                {
                    const auto corner = steep.shutterTangentU() * u + steep.shutterTangentV() * v;
                    Assert::IsTrue(dot3(corner, steep.axis) > -steep.length, L"in front of the emitter", LINE_INFO());
                }
            }
        }

        TEST_METHOD(spotGelAndGoboCompile)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter.radius = 0.01f;
            Assert::IsFalse(compileSpot(model).hasGel(), L"no gel", LINE_INFO());
            model.spot.gel = Color::linearSRGB(1.5f, 0.5f, 0.f);
            const auto gel = compileSpot(model).gel;
            Assert::AreEqual(1.f, x(gel), L"at most 1", LINE_INFO());
            Assert::AreEqual(0.5f, y(gel), 1e-6f, L"green", LINE_INFO());
            // the opening's colour and the on-axis readout take it
            const auto plain = emitterRadiance(light(LightType::Spot));
            Assert::IsTrue(z(emitterRadiance(model)) == 0.f && z(plain) > 0.f, L"no blue", LINE_INFO());
            model.spot.gel.reset();
            const auto unfiltered = spotAxisBrightness(model);
            model.spot.gel = Color::linearSRGB(0.5f, 0.5f, 0.5f);
            Assert::AreEqual(0.5f * unfiltered, spotAxisBrightness(model), 1e-3f * unfiltered, L"half the light",
                             LINE_INFO());

            model.spot.gobo = SpotGoboModel{"window", GoboPlane::Shutter, 90.f};
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.goboPlane == raytracer::SpotGoboPlane::Shutter, L"its plane", LINE_INFO());
            Assert::AreEqual(0.f, x(spot.goboTurn), 1e-6f, L"turned: cos 90", LINE_INFO());
            Assert::AreEqual(1.f, y(spot.goboTurn), 1e-6f, L"sin 90", LINE_INFO());
            Assert::IsFalse(spot.hasGobo(), L"its image comes from the resources", LINE_INFO());
        }

        TEST_METHOD(spotAxisBrightnessTakesTheGobosShare)
        {
            // a gobo of one colour all over: white light's luminance through it; for an emitter with an area and a
            // point
            const auto gobo = [](const Float4& color)
            {
                auto image = std::make_unique<raytracer::HDRImage>(Size2(2, 2));
                for (ASizeT index = 0; index < 4; ++index)
                {
                    (*image)[index] = color;
                }
                return std::make_shared<const raytracer::SpotGobo>(std::move(image));
            };
            const auto grey = gobo(Float4(0.25f, 0.25f, 0.25f, 0.f));
            const auto green = gobo(Float4(0.f, 0.5f, 0.f, 0.f));
            for (const auto radius : {0.02f, 0.f})
            {
                auto model = light(LightType::Spot);
                model.color = Color::linearSRGB(1.f, 1.f, 1.f);
                model.spot.emitter.radius = radius;
                const auto open = spotAxisBrightness(model);
                Assert::AreEqual(open, spotAxisBrightness(model, grey), 0.f, L"not one of the model", LINE_INFO());
                model.spot.gobo = SpotGoboModel{"window", GoboPlane::Gate, 0.f};
                Assert::AreEqual(open, spotAxisBrightness(model), 0.f, L"its image not given", LINE_INFO());
                Assert::AreEqual(0.25f * open, spotAxisBrightness(model, grey), 2e-3f * open, L"a quarter",
                                 LINE_INFO());
                Assert::AreEqual(0.5f * luminance(Float3(0.f, 1.f, 0.f)) * open, spotAxisBrightness(model, green),
                                 2e-3f * open, L"the green's share of the luminance", LINE_INFO());
            }
        }

        TEST_METHOD(spotReflectorLinesTheHullWithAMirror)
        {
            auto model = light(LightType::Spot);
            Assert::IsFalse(compileSpot(model).hasReflector(), L"a black hull", LINE_INFO());
            model.spot.reflector = Color::linearSRGB(0.9f, 0.8f, 1.5f);
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.hasReflector(), L"mirrored", LINE_INFO());
            Assert::AreEqual(0.8f, y(spot.hullReflectance), 1e-6f, L"its reflectance", LINE_INFO());
            Assert::AreEqual(1.f, z(spot.hullReflectance), L"at most 1", LINE_INFO());
            Assert::IsFalse(spot.mirrorImages(), L"discs: traced", LINE_INFO());
            model.spot.emitter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.04f, 0.04f)};
            model.spot.shutter = {SpotOutlineShape::Rectangle, 0.f, Float2(0.2f, 0.2f)};
            Assert::IsTrue(compileSpot(model).mirrorImages(), L"rectangles: mirror images", LINE_INFO());
            model.spot.emitter.size = Float2(0.f, 0.04f);
            Assert::IsFalse(compileSpot(model).hasReflector(), L"a point emitter's walls reflect nothing", LINE_INFO());
        }

        TEST_METHOD(discAndTubeLightsSpreadAPointLightsLightOverTheirArea)
        {
            // a disc turned 90 degrees about x: its front along +z; brightness 2 over one side's area
            auto disc = light(LightType::Disc);
            disc.radius = 0.5f;
            disc.rotation = Float3(90.f, 0.f, 0.f);
            const auto info = compileLight(disc);
            Assert::IsTrue(info.isShape(), L"a shape", LINE_INFO());
            Assert::AreEqual(0.f, length3(info.shape->axis - OneZ<Float4>()), 1e-6f, L"its front", LINE_INFO());
            Assert::AreEqual(0.f, length3(cross3(info.shape->tangentU, info.shape->tangentV) - info.shape->axis), 1e-6f,
                             L"u x v", LINE_INFO());
            Assert::AreEqual(Pi<Float>() * 2.f * 4.f / (Pi<Float>() * 0.25f), emittedLuminance(disc), 1e-4f,
                             L"one side", LINE_INFO());
            disc.twoSided = true;
            Assert::AreEqual(16.f, emittedLuminance(disc), 1e-4f, L"both sides", LINE_INFO());

            auto tube = light(LightType::Tube);
            tube.radius = 0.1f;
            tube.length = 2.f;
            const auto shape = compileLight(tube).shape;
            Assert::IsTrue(shape->kind == raytracer::ShapeLightKind::Tube, L"a tube", LINE_INFO());
            Assert::AreEqual(1.f, shape->halfLength, L"half its length", LINE_INFO());
            const auto area = 2.f * Pi<Float>() * 0.1f * 2.1f;
            Assert::AreEqual(Pi<Float>() * 2.f * 4.f / area, emittedLuminance(tube), 1e-4f, L"side and caps",
                             LINE_INFO());
            Assert::IsTrue(x(emitterRadiance(tube)) > 0.f, L"it glows", LINE_INFO());
        }

        TEST_METHOD(formLightsSpreadAPointLightsLightOverTheirForm)
        {
            // a ring of radius 0.5 (tube 0.05), turned to face along z, at the model's position
            auto ring = light(LightType::Form);
            ring.form = FormModel::of(FormKind::Torus);
            ring.form.tubeRadius = 0.1f;
            ring.scale = Float3(0.5f, 0.5f, 0.5f);
            ring.rotation = Float3(90.f, 0.f, 0.f);
            const auto info = compileLight(ring);
            Assert::IsTrue(info.isForm(), L"a form", LINE_INFO());
            Assert::AreEqual(0.f, length3(info.position - Float4(1.f, 2.f, 3.f, 1.f)), L"its center", LINE_INFO());
            Assert::AreEqual(0.f, length3(info.form->model * OneY<Float4>() - Float4(0.f, 0.f, 0.5f, 0.f)), 1e-6f,
                             L"scaled, then turned", LINE_INFO());
            const auto ringLuminance = Pi<Float>() * 2.f * 4.f / info.form->emittingArea;
            Assert::AreEqual(ringLuminance, emittedLuminance(ring), 1e-3f, L"over its glowing area", LINE_INFO());
            Assert::AreEqual(ringLuminance, rgbLuminance(info.emittance.rgb()), 1e-3f, L"its radiance", LINE_INFO());
            Assert::AreEqual(ringLuminance, rgbLuminance(emitterRadiance(ring)), 1e-3f, L"its glow", LINE_INFO());
            // 4 pi^2 0.45 0.05, less what it shines at itself
            const auto area = 4.f * Pi<Float>() * Pi<Float>() * 0.45f * 0.05f;
            Assert::IsTrue(info.form->emittingArea < area && info.form->emittingArea > 0.9f * area, L"its area",
                           LINE_INFO());

            // a disc's front alone, and a box as the box light
            auto disc = light(LightType::Form);
            disc.form = FormModel::of(FormKind::Disc);
            disc.scale = Float3(0.5f, 1.f, 0.5f);
            Assert::AreEqual(Pi<Float>() * 2.f * 4.f / (Pi<Float>() * 0.25f), emittedLuminance(disc), 2e-2f,
                             L"as the disc light", LINE_INFO());
            auto box = light(LightType::Form);
            box.form = FormModel::of(FormKind::Box);
            box.scale = Float3(0.5f, 0.25f, 0.5f);
            auto boxLight = light(LightType::Box);
            boxLight.size = Float3(1.f, 0.5f, 1.f);
            Assert::AreEqual(
                emittedLuminance(boxLight), emittedLuminance(box), 1e-3f, L"as the box light", LINE_INFO()
            );
        }

        TEST_METHOD(everyFormButThePlaneIsALight)
        {
            for (const auto& form : plainAndChangedForms())
            {
                auto model = light(LightType::Form);
                model.form = form;
                const auto info = compileLight(model);
                const auto plane = form.kind == FormKind::Plane;
                Assert::AreEqual(!plane, info.isForm(), L"its form", LINE_INFO());
                Assert::AreEqual(!plane, rgbLuminance(info.emittance.rgb()) > 0.f, L"its light", LINE_INFO());
                Assert::AreEqual(!plane, rgbLuminance(emitterRadiance(model)) > 0.f, L"its glow", LINE_INFO());
                model.scale = Zero<Float3>();
                Assert::IsTrue(std::isfinite(emittedLuminance(model)), L"of hardly any size", LINE_INFO());
            }
        }

        TEST_METHOD(meshLightsFitTheirSizeAndOnlyGlowWhereTheyAreTooFine)
        {
            // a prism of height 2 between two regular polygons of radius 1
            const auto prism = [](const ASizeT corners)
            {
                std::vector<Float2> outline;
                for (auto corner = Zero<ASizeT>(); corner < corners; ++corner)
                {
                    const auto angle = 2.f * Pi<Float>() * static_cast<Float>(corner) / static_cast<Float>(corners);
                    outline.emplace_back(std::cos(angle), std::sin(angle));
                }
                return raytracer::Mesh::buildLoftMesh(
                    outline, outline,
                    std::make_unique<raytracer::WideKDTreeTraverser<raytracer::FacetIntersection>>(),
                    std::make_unique<raytracer::BruteForceSAHKDTreeBalancer>()
                );
            };
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::Mesh);
            model.form.mesh = "prism";
            model.form.fit = 1.f;
            Assert::IsFalse(compileLight(model).isForm(), L"no mesh, no light", LINE_INFO());
            Assert::AreEqual(0.f, rgbLuminance(emitterRadiance(model)), L"and no glow", LINE_INFO());

            const auto coarse = prism(4);
            const auto info = compileLight(model, coarse.get());
            Assert::IsTrue(info.isForm() && info.form->form.get() == coarse.get(), L"the mesh itself", LINE_INFO());
            // fitted to 1: a square of half diagonal 0.5 and the height 1
            const auto area = 2.f * 0.5f + 4.f * std::sqrt(0.5f);
            Assert::AreEqual(area, info.form->emittingArea, 1e-4f, L"its area", LINE_INFO());

            const auto fine = prism(192);
            Assert::IsTrue(fine->getFaceCount() > raytracer::FacetEmitter::MaxFacets, L"many faces", LINE_INFO());
            const auto unlit = compileLight(model, fine.get());
            Assert::IsFalse(unlit.isForm(), L"too many", LINE_INFO());
            Assert::AreEqual(0.f, rgbLuminance(unlit.emittance.rgb()), L"no shadow rays", LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * 2.f * 4.f / (1.5f * Pi<Float>()), rgbLuminance(emitterRadiance(model, fine.get())), 1e-2f,
                L"its light over its area", LINE_INFO()
            );
        }

        TEST_METHOD(photometricLightsAimTheirProfileAtTheTarget)
        {
            auto model = light(LightType::Photometric);
            model.position = Float3(0.f, 2.f, 0.f);
            model.target = Float3(0.f, 2.f, -3.f);
            model.profile = "downlight";
            const auto info = compileLight(model);
            Assert::IsTrue(info.isPhotometric(), L"photometric", LINE_INFO());
            Assert::AreEqual(0.f, length3(info.photometric->axis + OneZ<Float4>()), 1e-6f, L"its nadir at the target",
                             LINE_INFO());
            Assert::AreEqual(0.f, length3(cross3(info.photometric->tangentU, info.photometric->tangentV)
                                          - info.photometric->axis), 1e-6f, L"u x v", LINE_INFO());
            Assert::IsFalse(info.photometric->profile != nullptr, L"its profile comes from the resources", LINE_INFO());
            Assert::AreEqual(Pi<Float>() * 2.f, emittedLuminance(model), 1e-5f, L"as a point light", LINE_INFO());
        }

        TEST_METHOD(honeycombSlopeIsTheCotangentOfItsCutoff)
        {
            auto model = light(LightType::Spot);
            Assert::AreEqual(0.f, compileSpot(model).honeycombSlope, L"passthrough", LINE_INFO());
            model.spot.filter = SpotFilter::Honeycomb;
            model.spot.cutoffAngle = 30.f;
            Assert::AreEqual(std::sqrt(3.f), compileSpot(model).honeycombSlope, 1e-5f, L"1 / tan 30", LINE_INFO());
            model.spot.cutoffAngle = 90.f;
            Assert::IsTrue(compileSpot(model).honeycombSlope > 0.f, L"a cut-off below 90 degrees", LINE_INFO());
        }

        TEST_METHOD(spotAxisBrightnessIsWhatTheShutterLetsThrough)
        {
            // a small emitter all seen through the shutter: its light from 1 + length away
            auto model = light(LightType::Spot);
            model.position = Float3(0.f, 2.f, 0.f);
            model.target = Float3(0.f, 0.f, 0.f);
            model.spot.emitter = {SpotOutlineShape::Disc, 0.01f, {}};
            model.spot.shutter = {SpotOutlineShape::Disc, 0.1f, {}};
            model.spot.length = 0.2f;
            const auto expected = 2.f / (1.2f * 1.2f);
            Assert::AreEqual(expected, spotAxisBrightness(model), 1e-3f * expected, L"a small emitter", LINE_INFO());
            model.spot.emitter.radius = 0.f;
            Assert::AreEqual(expected, spotAxisBrightness(model), 1e-5f * expected, L"a point emitter", LINE_INFO());
            model.spot.emitter.radius = 1e-4f;
            Assert::AreEqual(expected, spotAxisBrightness(model), 1e-3f * expected, L"a tiny emitter", LINE_INFO());

            model.spot.emitter.radius = 0.01f;
            model.spot.filter = SpotFilter::Honeycomb;
            model.spot.cutoffAngle = 1.f;
            const auto filtered = spotAxisBrightness(model);
            Assert::IsTrue(filtered > 0.3f * expected && filtered < 0.9f * expected, L"a honeycomb dims it",
                           LINE_INFO());

            model.spot.filter = SpotFilter::Passthrough;
            model.spot.shutter.radius = 0.f;
            Assert::AreEqual(0.f, spotAxisBrightness(model), L"a closed shutter", LINE_INFO());
        }

        TEST_METHOD(spotRotationTurnsTheModelAxesIntoTheSpotsFrame)
        {
            // straight down, oblique, level along +x (u along -z: beta at 90 degrees) and along -z, straight up; rolled
            for (const auto& target : {Float3(0.f, -1.f, 0.f), Float3(1.f, -1.f, 0.5f), Float3(2.f, 0.f, 0.f),
                                       Float3(0.f, 0.f, -2.f), Float3(0.f, 3.f, 0.f)})
            {
                for (const auto roll : {0.f, 30.f})
                {
                    auto model = light(LightType::Spot);
                    model.position = Float3(0.f, 0.f, 0.f);
                    model.target = target;
                    model.roll = roll;
                    const auto spot = compileSpot(model);
                    const auto rotation = spotRotation(spot);
                    // as ObjectGeometry applies it: about z, then y, then x, each in degrees
                    const auto matrix = rotate(
                        rotate(rotate(Identity<MFloat4x4>(), z(rotation), OneZ<Float4>()), y(rotation), OneY<Float4>()),
                        x(rotation), OneX<Float4>()
                    );
                    Assert::AreEqual(0.f, length3(matrix * OneX<Float4>() - spot.tangentU), 1e-5f, L"x along u",
                                     LINE_INFO());
                    Assert::AreEqual(0.f, length3(matrix * OneY<Float4>() - spot.axis), 1e-5f, L"y along the axis",
                                     LINE_INFO());
                    Assert::AreEqual(0.f, length3(matrix * OneZ<Float4>() + spot.tangentV), 1e-5f, L"z along -v",
                                     LINE_INFO());
                }
            }
        }

        TEST_METHOD(spotsOpeningGlowsWithItsEmittersRadiance)
        {
            auto model = light(LightType::Spot);
            model.target = Float3(1.f, 0.f, 3.f);
            model.spot.emitter = {SpotOutlineShape::Disc, 0.1f, Float2(0.2f, 0.2f)};
            Assert::AreEqual(rgbLuminance(compileLight(model).emittance.rgb()), rgbLuminance(emitterRadiance(model)),
                             1e-4f, L"the emitter's radiance", LINE_INFO());
            model.spot.emitter.radius = 0.f;
            Assert::AreEqual(0.f, rgbLuminance(emitterRadiance(model)), L"a point emitter shows nothing", LINE_INFO());
        }
    };
}
