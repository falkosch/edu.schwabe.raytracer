#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/BumpShader.h>
#include <raytracing/shading/shaders/WaterWavesShader.h>

namespace raytracer::test
{
    TEST_CLASS(WaterWavesShaderTest)
    {
        [[nodiscard]] static SceneIntersection hitAt(const Float4& normal, const Float width)
        {
            SceneIntersection hit;
            hit.vertex = Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.4), One<Float>());
            hit.msVertex = hit.vertex;
            hit.msSurfaceNormal = normal;
            hit.surfaceNormal = normal;
            hit.smoothedNormal = normal;
            hit.width = width;
            return hit;
        }

        // A box of water with the waves as its bumps
        [[nodiscard]] static std::unique_ptr<SceneObject> water(const WaveConditions& conditions)
        {
            auto object = std::make_unique<SceneObject>("water");
            object->setForm(std::make_unique<Box>());
            ObjectShader::Material material;
            const auto constant = [](const Float4& value)
            {
                return std::make_unique<Resources::ConstMaterialShader>(value);
            };
            material.diffusion = constant(Zero<Float4>());
            material.reflectance = constant(One<Float4>());
            material.specular = constant(Zero<Float4>());
            material.roughness = constant(Zero<Float4>());
            material.transmittance = constant(One<Float4>());
            material.refractionEta = constant(One<Float4>());
            material.emittance = constant(Zero<Float4>());
            material.normal = std::make_unique<BumpShader>(
                std::make_unique<WaterWavesShader>(conditions), One<Float>()
            );
            object->setMaterial(std::move(material));
            return object;
        }

    public:
        TEST_METHOD(theNormalIsTheWavesSlope)
        {
            const auto conditions = WaveConditions{};
            const auto object = water(conditions);
            Assert::IsTrue(object->takesWidth(), L"by the ray's width", LINE_INFO());
            const auto width = static_cast<Float>(0.02);
            auto hit = hitAt(OneY<Float4>(), width);
            const auto slope = WaterWaves(conditions).at(hit.vertex, width);
            object->bendNormal(hit, -OneY<Float4>());
            const auto expected = normalize3(Float4(-x(slope), One<Float>(), -z(slope), Zero<Float>()));
            Assert::IsTrue(allTrue(abs(hit.smoothedNormal - expected) < Float4(static_cast<Float>(1e-5))),
                           L"across the slope", LINE_INFO());
            Assert::IsTrue(y(hit.smoothedNormal) < static_cast<Float>(0.99999), L"not level", LINE_INFO());
        }

        TEST_METHOD(onlyWhatFacesUpHasWaves)
        {
            const auto object = water({});
            const auto context = SpectralContext(spectral::LAMBDA_MIN);
            for (const auto& normal : {OneX<Float4>(), -OneZ<Float4>(), -OneY<Float4>()})
            {
                auto hit = hitAt(normal, One<Float>());
                object->bendNormal(hit, -normal);
                Assert::IsTrue(allTrue(hit.smoothedNormal == normal), L"flat", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), x(object->shade(hit, context).roughness), L"smooth", LINE_INFO());
            }
        }

        // What of the waves a ray is too wide for makes the water rough: by the root of their mean square slope
        TEST_METHOD(whatTheRayDoesNotSeeIsRoughness)
        {
            const auto conditions = WaveConditions{};
            const auto waves = WaterWaves(conditions);
            const auto object = water(conditions);
            const auto context = SpectralContext(spectral::LAMBDA_MIN);
            const auto roughnessAt = [&](const Float width)
            {
                return x(object->shade(hitAt(OneY<Float4>(), width), context).roughness);
            };
            Assert::AreEqual(Zero<Float>(), roughnessAt(Zero<Float>()), L"close by a mirror", LINE_INFO());
            const auto closeBy = roughnessAt(static_cast<Float>(0.05));
            const auto afar = roughnessAt(static_cast<Float>(1000));
            Assert::IsTrue(closeBy > Zero<Float>() && closeBy < afar, L"rougher from afar", LINE_INFO());
            Assert::AreEqual(waves.hiddenSlopes(static_cast<Float>(1000)), afar * afar, static_cast<Float>(1e-5),
                             L"all slopes", LINE_INFO());
            // (Cox and Munk 1954 for a wind of 5 m/s: a mean square of 0.003 + 0.00512 * 5)
            Assert::AreEqual(static_cast<Float>(0.0286), afar * afar, static_cast<Float>(0.008), L"as measured",
                             LINE_INFO());
        }
    };
}
