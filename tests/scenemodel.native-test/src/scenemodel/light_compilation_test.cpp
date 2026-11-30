#include "scenemodel_tests.h"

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
    };
}
