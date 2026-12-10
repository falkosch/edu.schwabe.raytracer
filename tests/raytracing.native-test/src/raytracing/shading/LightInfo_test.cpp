#include "raytracing_tests.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

namespace raytracer::test
{
    // Photopic Y matches spectrumToXYZ's Y convention: Σ(SPD·ȳ) / Σ(ȳ).
    static Float computeY(const spectral::Spectrum& spectrum, const Float heroLambda)
    {
        return y(spectral::spectrumToXYZ(spectrum, spectral::makeXYZContext(heroLambda)));
    }

    TEST_CLASS (LightInfoTest)
    {
        public
        :
        TEST_METHOD(anAngularRadiusComesWithItsSineAndCosine)
        {
            LightInfo light;
            Assert::AreEqual(Zero<Float>(), light.angularRadius(), L"default radius", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), light.angularRadiusSine(), L"default sine", LINE_INFO());
            Assert::AreEqual(One<Float>(), light.angularRadiusCosine(), L"default cosine", LINE_INFO());

            const auto radius = static_cast<Float>(0.3);
            light.setAngularRadius(radius);
            const auto tolerance = static_cast<Float>(1e-6);
            Assert::AreEqual(radius, light.angularRadius(), L"radius", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.29552020666), light.angularRadiusSine(), tolerance, L"sine", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.95533648912), light.angularRadiusCosine(), tolerance, L"cosine", LINE_INFO()
            );
        }

        TEST_METHOD(defaultConstructsAsRGBKind)
        {
            const LightInfo light;
            Assert::IsTrue(light.kind == EmitterKind::RGB, L"default kind", LINE_INFO());
            Assert::AreEqual(One<Float>(), light.intensity, L"default intensity", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), light.temperatureKelvin, L"default temperatureKelvin", LINE_INFO());
        }

        TEST_METHOD(blackbodyFactorySetsFields)
        {
            const auto light = LightInfo::blackbody(static_cast<Float>(3000), One<Float>());
            Assert::IsTrue(light.kind == EmitterKind::Blackbody, L"kind", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3000), light.temperatureKelvin, L"temperature", LINE_INFO());
            Assert::IsTrue(light.intensity > Zero<Float>(), L"normalized intensity > 0", LINE_INFO());
        }

        TEST_METHOD(d65FactorySetsKind)
        {
            const auto light = LightInfo::d65(One<Float>());
            Assert::IsTrue(light.kind == EmitterKind::D65, L"kind", LINE_INFO());
            Assert::IsTrue(light.intensity > Zero<Float>(), L"intensity > 0", LINE_INFO());
        }

        TEST_METHOD(illuminantAFactorySetsKind)
        {
            const auto light = LightInfo::illuminantA(One<Float>());
            Assert::IsTrue(light.kind == EmitterKind::IlluminantA, L"kind", LINE_INFO());
            Assert::IsTrue(light.intensity > Zero<Float>(), L"intensity > 0", LINE_INFO());
        }

        // brightness=1 should yield Y=1 across the visible band, regardless of color.
        TEST_METHOD(blackbody3000KAtBrightness1YieldsUnitY)
        {
            const auto light = LightInfo::blackbody(static_cast<Float>(3000), One<Float>());
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto spd = sampleEmitter(light, wavelengths);
            Assert::AreEqual(One<Float>(), computeY(spd, spectral::LAMBDA_MIN), static_cast<Float>(1e-3),
                             L"Y == 1 at brightness=1", LINE_INFO());
        }

        TEST_METHOD(blackbody9500KAtBrightness1YieldsUnitY)
        {
            const auto light = LightInfo::blackbody(static_cast<Float>(9500), One<Float>());
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto spd = sampleEmitter(light, wavelengths);
            Assert::AreEqual(One<Float>(), computeY(spd, spectral::LAMBDA_MIN), static_cast<Float>(1e-3),
                             L"Y == 1 at brightness=1", LINE_INFO());
        }

        TEST_METHOD(d65AtBrightness1YieldsUnitY)
        {
            const auto light = LightInfo::d65(One<Float>());
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto spd = sampleEmitter(light, wavelengths);
            Assert::AreEqual(One<Float>(), computeY(spd, spectral::LAMBDA_MIN), static_cast<Float>(1e-3),
                             L"Y == 1 at brightness=1", LINE_INFO());
        }

        TEST_METHOD(illuminantAAtBrightness1YieldsUnitY)
        {
            const auto light = LightInfo::illuminantA(One<Float>());
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto spd = sampleEmitter(light, wavelengths);
            Assert::AreEqual(One<Float>(), computeY(spd, spectral::LAMBDA_MIN), static_cast<Float>(1e-3),
                             L"Y == 1 at brightness=1", LINE_INFO());
        }

        // Two different emitter kinds at the same brightness should produce the same Y —
        // that is the calibration's whole point.
        TEST_METHOD(equalBrightnessProducesEqualYAcrossKinds)
        {
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto bbCool = LightInfo::blackbody(static_cast<Float>(9500), Half<Float>());
            const auto bbWarm = LightInfo::blackbody(static_cast<Float>(3000), Half<Float>());
            const auto d65 = LightInfo::d65(Half<Float>());
            const auto a = LightInfo::illuminantA(Half<Float>());

            const auto yCool = computeY(sampleEmitter(bbCool, wavelengths), spectral::LAMBDA_MIN);
            const auto yWarm = computeY(sampleEmitter(bbWarm, wavelengths), spectral::LAMBDA_MIN);
            const auto yD65 = computeY(sampleEmitter(d65, wavelengths), spectral::LAMBDA_MIN);
            const auto yA = computeY(sampleEmitter(a, wavelengths), spectral::LAMBDA_MIN);

            Assert::AreEqual(
                yCool, yWarm, static_cast<Float>(1e-3), L"3000K Y == 9500K Y at same brightness", LINE_INFO()
            );
            Assert::AreEqual(
                yCool, yD65, static_cast<Float>(1e-3), L"blackbody Y == D65 Y at same brightness", LINE_INFO()
            );
            Assert::AreEqual(
                yCool, yA, static_cast<Float>(1e-3), L"blackbody Y == illuminantA Y at same brightness", LINE_INFO()
            );
        }

        // Banded spectra at one brightness are as bright, whatever their colour: averaged over a full render's 9
        // sub-samples, each wavelength the mean over its stratum (each context normalizes by its own wavelengths'
        // y-bar: within 1.5 % for a blue band on the steep side of y-bar)
        TEST_METHOD(bandedLightsOfOneBrightnessAreAsBright)
        {
            const auto luminance = [](const LightInfo& light)
            {
                constexpr ASizeT Strata = 9;
                const auto width = spectral::DELTA_LAMBDA / static_cast<Float>(Strata);
                auto sum = Zero<Float>();
                for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum)
                {
                    const auto hero = spectral::LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * width;
                    sum += computeY(sampleEmitter(light, spectral::wavelengthsAt(hero), width), hero);
                }
                return sum / static_cast<Float>(Strata);
            };
            const auto band = [](const Float peak)
            {
                return std::make_shared<const spectral::CumulativeSpectrum>(
                    spectral::CumulativeSpectrum::narrowBand(peak, static_cast<Float>(20))
                );
            };
            const auto green = LightInfo::banded(band(static_cast<Float>(530)), Two<Float>());
            const auto blue = LightInfo::banded(band(static_cast<Float>(450)), Two<Float>());
            Assert::IsTrue(green.kind == EmitterKind::Banded, L"banded", LINE_INFO());
            Assert::AreEqual(Two<Float>(), luminance(green), static_cast<Float>(0.03), L"green", LINE_INFO());
            Assert::AreEqual(Two<Float>(), luminance(blue), static_cast<Float>(0.03), L"blue", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x1(sampleEmitter(LightInfo::banded(nullptr, One<Float>()),
                                                             spectral::wavelengthsAt(spectral::LAMBDA_MIN)).data),
                             L"none without bands", LINE_INFO());
        }

        // brightness scales the SPD linearly: doubling brightness doubles Y.
        TEST_METHOD(brightnessScalesYLinearly)
        {
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto light1 = LightInfo::blackbody(static_cast<Float>(5500), One<Float>());
            const auto light2 = LightInfo::blackbody(static_cast<Float>(5500), Two<Float>());
            const auto y1 = computeY(sampleEmitter(light1, wavelengths), spectral::LAMBDA_MIN);
            const auto y2 = computeY(sampleEmitter(light2, wavelengths), spectral::LAMBDA_MIN);
            Assert::AreEqual(Two<Float>() * y1, y2, static_cast<Float>(1e-3), L"Y(2x) == 2 * Y(1x)", LINE_INFO());
        }

        // Calibration should be hero-lambda-independent for a given factory result —
        // brightness=1 means Y=1 regardless of which 8 wavelengths the renderer samples.
        TEST_METHOD(d65YIsHeroLambdaIndependent)
        {
            const auto light = LightInfo::d65(One<Float>());
            const Float hero1 = spectral::LAMBDA_MIN;
            const auto hero2 = static_cast<Float>(555);
            const auto spd1 = sampleEmitter(light, spectral::wavelengthsAt(hero1));
            const auto spd2 = sampleEmitter(light, spectral::wavelengthsAt(hero2));
            const auto y1 = computeY(spd1, hero1);
            const auto y2 = computeY(spd2, hero2);
            Assert::AreEqual(y1, y2, static_cast<Float>(0.05), L"D65 Y stable across hero shifts", LINE_INFO());
        }

        // An RGB light of white is D65 (the white of sRGB), proportional at every wavelength
        TEST_METHOD(rgbWhiteLightIsD65)
        {
            LightInfo white;
            white.emittance = RGBS{zeroW(One<Float4>())};
            const auto d65 = LightInfo::d65(One<Float>());
            for (const auto hero :
                 std::initializer_list<Float>{spectral::LAMBDA_MIN, static_cast<Float>(403), static_cast<Float>(427)})
            {
                const auto wavelengths = spectral::wavelengthsAt(hero);
                const auto ratio = sampleEmitter(white, wavelengths).data / sampleEmitter(d65, wavelengths).data;
                const auto first = x1(ratio);
                Assert::IsTrue(
                    allTrue(abs(ratio - Float8(first)) <= Float8(static_cast<Float>(0.005) * first)), L"D65's shape",
                    LINE_INFO()
                );
            }
        }

        // The blackbody chromaticity should shift with temperature: warmer 3000K should
        // produce a redder (higher X/Y, lower Z/Y) chromaticity than cooler 9500K.
        TEST_METHOD(blackbodyTemperatureShiftsChromaticity)
        {
            const auto wavelengths = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
            const auto warm = sampleEmitter(LightInfo::blackbody(static_cast<Float>(3000), One<Float>()), wavelengths);
            const auto cool = sampleEmitter(LightInfo::blackbody(static_cast<Float>(9500), One<Float>()), wavelengths);
            const auto warmXYZ = spectral::spectrumToXYZ(warm, spectral::makeXYZContext(spectral::LAMBDA_MIN));
            const auto coolXYZ = spectral::spectrumToXYZ(cool, spectral::makeXYZContext(spectral::LAMBDA_MIN));
            // X/Y warmer (more red), Z/Y colder (less blue) at low T; opposite at high T.
            Assert::IsTrue(x(warmXYZ) / y(warmXYZ) > x(coolXYZ) / y(coolXYZ),
                           L"3000K x-chromaticity > 9500K", LINE_INFO());
            Assert::IsTrue(z(warmXYZ) / y(warmXYZ) < z(coolXYZ) / y(coolXYZ),
                           L"3000K z-chromaticity < 9500K", LINE_INFO());
        }
    };
}
