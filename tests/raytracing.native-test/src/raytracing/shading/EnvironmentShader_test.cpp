#include "raytracing_tests.h"

#include "StubSceneShader.h"

#include <raytracing/shading/SceneShader.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/EnvironmentShader.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/wavelengths.h>

namespace raytracer::test
{
    static const Float TEST_HERO = spectral::LAMBDA_MIN + spectral::LAMBDA_RANGE * Half<Float>();

    // Function-local static: the context's construction depends on statics of other translation units.
    static const SpectralContext& testSpectralContext()
    {
        static const SpectralContext context{TEST_HERO};
        return context;
    }

    static BackgroundQuery query(const Float4& dir)
    {
        return BackgroundQuery{dir, testSpectralContext()};
    }

    static Float4 toRGB(const spectral::Spectrum& s)
    {
        return spectral::xyzToDisplayRGB(spectral::spectrumToXYZ(s, spectral::makeXYZContext(TEST_HERO))).value;
    }

    TEST_CLASS (EnvironmentShaderTest)
    {
        public
        :
        TEST_METHOD(singlePixelImageProducesNonZeroSpectrum)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()};
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto result = shader.sample(sceneShader, query(OneY<Float4>()));
            const auto color = toRGB(result);

            Assert::IsTrue(x(color) > Zero<Float>(), L"r nonzero", LINE_INFO());
            Assert::IsTrue(y(color) > Zero<Float>(), L"g nonzero", LINE_INFO());
            Assert::IsTrue(z(color) > Zero<Float>(), L"b nonzero", LINE_INFO());
            Assert::IsTrue(z(color) > x(color), L"blue > red for (0.25, 0.5, 0.75)", LINE_INFO());
        }

        TEST_METHOD(yComponentIsIgnored)
        {
            HDRImage image{Size2{2, 2}};
            image[0] = Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(0.3), One<Float>()};
            image[1] = Float4{static_cast<Float>(0.4), Half<Float>(), static_cast<Float>(0.6), One<Float>()};
            image[2] = Float4{static_cast<Float>(0.7), static_cast<Float>(0.8), static_cast<Float>(0.9), One<Float>()};
            image[3] = Float4{One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()};
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto a = toRGB(shader.sample(
                sceneShader,
                query(Float4{static_cast<Float>(0.3), NegativeOne<Float>(), static_cast<Float>(0.7), Zero<Float>()})
            ));
            const auto b = toRGB(shader.sample(
                sceneShader,
                query(Float4{static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.7), Zero<Float>()})
            ));

            Assert::AreEqual(x(a), x(b), static_cast<Float>(0.01), L"y=-1 vs y=1 r", LINE_INFO());
            Assert::AreEqual(y(a), y(b), static_cast<Float>(0.01), L"y=-1 vs y=1 g", LINE_INFO());
            Assert::AreEqual(z(a), z(b), static_cast<Float>(0.01), L"y=-1 vs y=1 b", LINE_INFO());
        }

        TEST_METHOD(latitudeLongitudeZenithShowsTheTopRow)
        {
            // Black rows with a white top row (v = 1): straight up must not wrap to the bottom row
            HDRImage image{Size2{4, 4}};
            for (auto i = Zero<ASizeT>(); i < 16; ++i)
            {
                image[i] = i < 12 ? OneW<Float4>() : One<Float4>();
            }
            const EnvironmentShader shader{image, EnvironmentProjection::LatitudeLongitude};
            const StubSceneShader sceneShader{};

            const auto up = toRGB(shader.sample(sceneShader, query(OneY<Float4>())));
            const auto down = toRGB(shader.sample(
                sceneShader, query(Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()})
            ));

            Assert::IsTrue(y(up) > Half<Float>(), L"zenith white", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(down), static_cast<Float>(1e-6), L"nadir black", LINE_INFO());
        }

        TEST_METHOD(blackBackgroundProducesZeroSpectrum)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = Zero<Float4>();
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto color = toRGB(shader.sample(sceneShader, query(Zero<Float4>())));

            Assert::AreEqual(Zero<Float>(), x(color), static_cast<Float>(1e-6), L"r", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(color), static_cast<Float>(1e-6), L"g", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(color), static_cast<Float>(1e-6), L"b", LINE_INFO());
        }
    };
}
