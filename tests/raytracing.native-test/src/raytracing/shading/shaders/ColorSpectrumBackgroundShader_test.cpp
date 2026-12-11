#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/ColorSpectrumBackgroundShader.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>

#include <memory>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(ColorSpectrumBackgroundShaderTest)
    {
    public:
        // Every direction shows the context's colour spectrum times the scale: its means over the tents
        TEST_METHOD(everyDirectionShowsTheColourSpectrumTimesTheScale)
        {
            const auto spectrum = std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::measured(
                    static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})
                )
            );
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const std::vector<std::unique_ptr<LightInfo>> lights;
            const SpectralContext context{static_cast<Float>(437), RGBS{}, lights, Bandwidth, {spectrum, spectrum}};
            const ColorSpectrumBackgroundShader shader{1, Two<Float>()};
            const StubSceneShader sceneShader;
            const auto expected = spectrum->meanAt(context.wavelengths, Bandwidth) * Two<Float8>();
            for (const auto& direction : {OneY<Float4>(), -OneX<Float4>()})
            {
                const auto radiance = shader.sample(sceneShader, BackgroundQuery{direction, context});
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::AreEqual(expected[lane], radiance.data[lane], L"the means, scaled", LINE_INFO());
                }
            }
        }
    };
}
