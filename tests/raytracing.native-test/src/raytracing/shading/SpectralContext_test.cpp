#include "raytracing_tests.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

#include <cmath>
#include <limits>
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

        // Absorption lengths are upsampled through the colour that white light has after a reference distance: the
        // lengths of a colour picked for a distance (the sample's w) give that colour's spectrum back at that distance
        TEST_METHOD(absorptionLengthsKeepTheColourPickedForADistance)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto distance = static_cast<Float>(0.8);
            const auto colour =
                Float4{static_cast<Float>(0.2), static_cast<Float>(0.6), static_cast<Float>(0.9), Zero<Float>()};
            const auto lengths = blend<false, false, false, true>(Float4(-distance) / log(colour), Float4(distance));
            const auto transmittance =
                exp(Float8(-distance) / context.absorptionLengthsFromRGB(lengths).data);
            const auto basis = spectral::smitsBasisAt(context.wavelengths);
            const auto expected = min(
                One<Float8>(), spectral::rgbToSpectrum(colour, basis) / spectral::rgbToSpectrum(zeroW(One<Float4>()), basis)
            );
            alignas(YMM_ALIGNMENT) Float e[Float8::SIZE];
            alignas(YMM_ALIGNMENT) Float a[Float8::SIZE];
            store(expected, e);
            store(transmittance, a);
            for (ASizeT i = 0; i < Float8::SIZE; ++i)
            {
                Assert::AreEqual(e[i], a[i], static_cast<Float>(1e-4), L"the colour's spectrum", LINE_INFO());
                Assert::IsTrue(a[i] >= Zero<Float>() && a[i] <= One<Float>(), L"a transmittance", LINE_INFO());
            }
        }

        // Without a reference the largest length is one: grey lengths stay what they are at every wavelength
        TEST_METHOD(greyAbsorptionLengthsStayTheirLength)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto length = static_cast<Float>(10);
            alignas(YMM_ALIGNMENT) Float a[Float8::SIZE];
            store(context.absorptionLengthsFromRGB(zeroW(Float4(length))).data, a);
            for (ASizeT i = 0; i < Float8::SIZE; ++i)
            {
                Assert::AreEqual(length, a[i], static_cast<Float>(1e-4) * length, L"the length", LINE_INFO());
            }
        }

        // An opaque channel (0) and a clear one (infinite) give lengths that are numbers: none negative, none NaN
        TEST_METHOD(opaqueAndClearChannelsGiveLengths)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto lengths =
                Float4{Zero<Float>(), std::numeric_limits<Float>::infinity(), One<Float>(), Zero<Float>()};
            alignas(YMM_ALIGNMENT) Float a[Float8::SIZE];
            store(context.absorptionLengthsFromRGB(lengths).data, a);
            for (ASizeT i = 0; i < Float8::SIZE; ++i)
            {
                Assert::IsTrue(a[i] >= Zero<Float>(), L"a length", LINE_INFO());
            }
            // all clear: no absorption at any wavelength
            store(
                exp(-One<Float8>()
                    / context.absorptionLengthsFromRGB(zeroW(Float4(std::numeric_limits<Float>::infinity()))).data),
                a
            );
            for (ASizeT i = 0; i < Float8::SIZE; ++i)
            {
                Assert::AreEqual(One<Float>(), a[i], L"clear", LINE_INFO());
            }
        }

        TEST_METHOD(meanFreePathsFromRGBMatchesSpectralRgbToSpectrum)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto rgb =
                Float4{static_cast<Float>(0.09), static_cast<Float>(0.045), static_cast<Float>(0.02), Zero<Float>()};
            assertSpectraEqual(spectral::rgbToSpectrum(rgb, spectral::smitsBasisAt(context.wavelengths)),
                               context.meanFreePathsFromRGB(rgb).data, L"Smits' spectra as they are");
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
