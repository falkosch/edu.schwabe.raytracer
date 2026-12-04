#include "raytracing_tests.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

#include <cmath>
#include <memory>
#include <vector>

namespace raytracer::test
{
    // The context and the reference compute the same expressions along different call paths, which a compiler may
    // contract or fold differently (clang-cl: 1 ULP), so compare with a small relative tolerance.
    static void assertSpectraEqual(const Float8& expected, const Float8& actual, const wchar_t* message)
    {
        const Float e[] = {x1(expected), x2(expected), x3(expected), x4(expected),
                           x5(expected), x6(expected), x7(expected), x8(expected)};
        const Float a[] = {x1(actual), x2(actual), x3(actual), x4(actual),
                           x5(actual), x6(actual), x7(actual), x8(actual)};
        for (ASizeT i = 0; i < spectral::SPECTRAL_SAMPLES; ++i)
        {
            Assert::AreEqual(
                e[i], a[i], static_cast<Float>(1e-6) * max(One<Float>(), std::abs(e[i])), message, LINE_INFO()
            );
        }
    }

    TEST_CLASS (SpectralContextTest)
    {
        public
        :
        TEST_METHOD(derivesWavelengthsAndXYZContextFromHeroLambda)
        {
            const SpectralContext context{static_cast<Float>(437)};
            const auto expectedXYZ = spectral::makeXYZContext(static_cast<Float>(437));

            Assert::AreEqual(static_cast<Float>(437), context.heroLambda, L"hero wavelength", LINE_INFO());
            assertSpectraEqual(spectral::wavelengthsAt(static_cast<Float>(437)), context.wavelengths, L"wavelengths");
            assertSpectraEqual(expectedXYZ.cmf.yBar, context.xyz.cmf.yBar, L"CMF at the wavelengths");
            Assert::AreEqual(expectedXYZ.rcpYBarSum, context.xyz.rcpYBarSum, L"Y normalization", LINE_INFO());
        }

        TEST_METHOD(withoutSceneLightingHasNoAmbientAndNoLights)
        {
            const SpectralContext context{static_cast<Float>(437)};
            assertSpectraEqual(Zero<Float8>(), context.ambient.data, L"ambient is zero");
            Assert::IsTrue(context.lightEmittance.empty(), L"no light spectra", LINE_INFO());
        }

        TEST_METHOD(fromRGBMatchesSpectralFromRGB)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto rgb =
                Float4{static_cast<Float>(0.8), static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>()};
            assertSpectraEqual(spectral::fromRGB(static_cast<Float>(512), rgb).data, context.fromRGB(rgb).data,
                               L"same upsampling as fromRGB");
        }

        TEST_METHOD(reflectanceFromRGBMatchesSpectralRgbToReflectance)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto rgb =
                Float4{static_cast<Float>(0.8), static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>()};
            assertSpectraEqual(spectral::rgbToReflectance(rgb, spectral::smitsBasisAt(context.wavelengths)),
                               context.reflectanceFromRGB(rgb).data, L"same upsampling as rgbToReflectance");
        }

        TEST_METHOD(precomputesAmbientAndLightSpectra)
        {
            const auto ambientLight =
                RGBS{Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(0.3), Zero<Float>()}};

            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(LightInfo::blackbody(static_cast<Float>(3000), Two<Float>())));
            lights.push_back(std::make_unique<LightInfo>(LightInfo::d65(One<Float>())));
            lights.push_back(std::make_unique<LightInfo>());
            lights.back()->emittance =
                RGBS{Float4{static_cast<Float>(0.9), static_cast<Float>(0.6), static_cast<Float>(0.2), Zero<Float>()}};

            const SpectralContext context{static_cast<Float>(437), ambientLight, lights};

            assertSpectraEqual(
                spectral::fromRGB(static_cast<Float>(437), ambientLight.value).data, context.ambient.data,
                L"upsampled ambient light"
            );
            Assert::AreEqual(lights.size(), context.lightEmittance.size(), L"one spectrum per light", LINE_INFO());
            for (ASizeT i = 0; i < lights.size(); ++i)
            {
                assertSpectraEqual(sampleEmitter(*lights[i], context.wavelengths).data,
                                   context.lightEmittance[i].data, L"light spectrum");
            }
        }

        TEST_METHOD(aSpotsGelLetsItsReflectanceSpectrumPass)
        {
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(LightInfo::d65(One<Float>())));
            lights.back()->spot = SpotLightGeometry{};
            lights.back()->spot->gel =
                Float4{static_cast<Float>(0.9), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()};
            const SpectralContext context{static_cast<Float>(437), RGBS{}, lights};
            const auto expected =
                sampleEmitter(*lights[0], context.wavelengths)
                * context
                      .reflectanceFromRGB(
                          Float4{
                              static_cast<Float>(0.9), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()
                          }
                      )
                      .data;
            assertSpectraEqual(expected.data, context.lightEmittance[0].data, L"filtered by the gel");
        }
    };
}
