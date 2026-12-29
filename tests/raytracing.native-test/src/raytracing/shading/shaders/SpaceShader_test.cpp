#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/ColorEnvironmentShader.h>
#include <raytracing/shading/shaders/SpaceShader.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <memory>

namespace raytracer::test
{
    TEST_CLASS(SpaceShaderTest)
    {
    public:
        // It shows the field's stars turned and brightened, the glow to rays that gather light
        TEST_METHOD(itShowsTheTurnedField)
        {
            const auto field = std::make_shared<const sky::StarField>(8, One<Float>());
            // the field's axes in the world: its pole along +x, its middle along +z
            const auto orientation = MFloat4x4(OneZ<Float4>(), OneX<Float4>(), OneY<Float4>(), OneW<Float4>());
            const SpaceShader shader{sky::Heavens(sky::PlacedStars(field, orientation, Two<Float>()))};
            const StubSceneShader sceneShader;
            const SpectralContext context{spectral::LAMBDA_MIN + static_cast<Float>(20)};
            const auto spread = static_cast<Float>(0.01);
            const auto aside =
                Float4(static_cast<Float>(0.3), static_cast<Float>(0.2), static_cast<Float>(-0.8), Zero<Float>());
            const auto alike = [](const Float8& expected, const Float8& actual)
            {
                return allTrue(abs(actual - expected) <= expected * Float8(static_cast<Float>(1e-3)));
            };
            for (const auto& inField : {OneY<Float4>(), OneX<Float4>(), normalize3(aside)})
            {
                const auto direction = orientation * inField;
                const auto expected = field->radiance(inField, spread, context.wavelengths) * Two<Float8>();
                const auto stars = shader.sample(sceneShader, BackgroundQuery{direction, context, spread}).data;
                Assert::IsTrue(alike(expected, stars), L"the stars", LINE_INFO());
                const auto glow = field->glow(inField, context.wavelengths) * Two<Float8>();
                const BackgroundQuery query{direction, context, spread, true};
                Assert::IsTrue(alike(glow, shader.sample(sceneShader, query).data), L"the glow", LINE_INFO());
            }
            Assert::IsTrue(shader.samplesImage(), L"it is filtered over the rays", LINE_INFO());
            Assert::IsTrue(shader.showsPoints(), L"the denoiser hears of them", LINE_INFO());
        }

        // As a light it is even, with the stars' mean
        TEST_METHOD(itLightsAsAnEnvironment)
        {
            const sky::PlacedStars stars(
                std::make_shared<const sky::StarField>(8, One<Float>()), Identity<MFloat4x4>(), static_cast<Float>(1e8)
            );
            const ColorEnvironmentShader environment{
                std::make_unique<SpaceShader>(sky::Heavens(stars)), stars.meanRGB()
            };
            Assert::IsTrue(environment.samplesImage(), L"filtered", LINE_INFO());
            Assert::IsTrue(environment.showsPoints(), L"with points of light", LINE_INFO());
            Assert::IsFalse(environment.black(), L"it lights", LINE_INFO());
            Assert::AreEqual(
                stars.meanLuminance() * Pi<Float>(), environment.irradiance(OneY<Float4>()),
                static_cast<Float>(0.02) * stars.meanLuminance() * Pi<Float>(), L"its light", LINE_INFO()
            );
        }
    };
}
