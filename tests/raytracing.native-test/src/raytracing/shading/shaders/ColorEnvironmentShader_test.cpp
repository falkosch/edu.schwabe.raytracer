#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/ColorEnvironmentShader.h>
#include <raytracing/shading/shaders/ColorSpectrumBackgroundShader.h>
#include <raytracing/shading/shaders/RGBBackgroundShader.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>

#include <memory>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(ColorEnvironmentShaderTest)
    {
    public:
        // It shows what the colour's own shader shows, RGB or a spectrum
        TEST_METHOD(itShowsTheColoursRadiance)
        {
            const auto spectrum = std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::measured(
                    static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})
                )
            );
            const std::vector<std::unique_ptr<LightInfo>> lights;
            const SpectralContext context{
                static_cast<Float>(437), RGBS{}, lights, static_cast<Float>(6.25), {spectrum}
            };
            const StubSceneShader sceneShader;
            const auto rgb = zeroW(Float4(static_cast<Float>(0.3), Half<Float>(), Two<Float>(), Zero<Float>()));
            const auto assertShows = [&](std::unique_ptr<const SceneShader::BackgroundShader> shown)
            {
                const BackgroundQuery query{OneY<Float4>(), context};
                const auto expected = shown->sample(sceneShader, query);
                const ColorEnvironmentShader environment{std::move(shown), rgb};
                Assert::IsTrue(
                    allTrue(expected.data == environment.sample(sceneShader, query).data), L"the same", LINE_INFO()
                );
                Assert::IsTrue(allTrue(environment.meanRGB() == rgb), L"its mean", LINE_INFO());
            };
            assertShows(std::make_unique<RGBBackgroundShader>(RGBS(rgb)));
            assertShows(std::make_unique<ColorSpectrumBackgroundShader>(0, Two<Float>()));
        }

        // As a light: the same density in every direction, pi times its luminance on every surface; none for black
        TEST_METHOD(itLightsFromEveryDirectionAlike)
        {
            const auto environmentOf = [](const Float4& rgb)
            {
                return ColorEnvironmentShader{std::make_unique<RGBBackgroundShader>(RGBS(rgb)), rgb};
            };
            const auto environment = environmentOf(zeroW(Float4(Two<Float>())));
            Assert::IsFalse(environment.black(), L"it lights", LINE_INFO());
            Assert::IsFalse(environment.hasPeaks(), L"no peaks", LINE_INFO());
            const auto density = One<Float>() / (static_cast<Float>(4) * Pi<Float>());
            for (const auto& direction :
                 {OneY<Float4>(), -OneZ<Float4>(),
                  normalize3(Float4(static_cast<Float>(0.3), static_cast<Float>(-0.7), Half<Float>(), Zero<Float>()))})
            {
                Assert::AreEqual(
                    density, environment.density(direction), static_cast<Float>(1e-3) * density, L"its density",
                    LINE_INFO()
                );
                Assert::AreEqual(
                    Two<Float>() * Pi<Float>(), environment.irradiance(direction), static_cast<Float>(1e-2),
                    L"its irradiance", LINE_INFO()
                );
            }
            Assert::IsTrue(environmentOf(Zero<Float4>()).black(), L"black", LINE_INFO());
        }
    };
}
