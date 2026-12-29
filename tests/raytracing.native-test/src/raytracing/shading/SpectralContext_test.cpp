#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SceneShader.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/SpotLightGeometry.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/RGBUpsampling.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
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
            assertSpectraEqual(expectedXYZ.cmf.yBar, context.signal.weights[1], L"CMF at the wavelengths");
            Assert::AreEqual(expectedXYZ.rcpYBarSum, y(context.signal.normalization), L"Y normalization", LINE_INFO());
            Assert::IsTrue(context.range.isVisible(), L"the observer's range", LINE_INFO());
        }

        // A sensor's context takes the wavelengths of its range, and its lights' spectra there: an 850 nm band is no
        // light to the observer
        TEST_METHOD(aSensorsContextTakesItsRange)
        {
            const auto sensor = spectral::builtInSensor(spectral::Sensor::Infrared);
            const auto& range = sensor->getRange();
            SceneShader::LightsCollection lights;
            lights.push_back(std::make_unique<LightInfo>(LightInfo::banded(
                std::make_shared<const spectral::CumulativeSpectrum>(
                    spectral::CumulativeSpectrum::narrowBand(static_cast<Float>(850), static_cast<Float>(40))
                ),
                One<Float>()
            )));
            const auto hero = range.first + static_cast<Float>(3);
            const SpectralContext infrared{hero, Zero<RGBS>(), lights, range.step(), {}, {}, sensor.get()};
            assertSpectraEqual(spectral::wavelengthsAt(hero, range), infrared.wavelengths, L"wavelengths");
            Assert::IsTrue(
                infrared.signal.brightnessOf(infrared.lightEmittance.front()) > static_cast<Float>(0.1), L"it lights",
                LINE_INFO()
            );
            const SpectralContext visible{static_cast<Float>(400), Zero<RGBS>(), lights};
            assertSpectraEqual(Zero<Float8>(), visible.lightEmittance.front().data, L"dark to the eye");
        }

        // To a sensor of one channel, the contexts that a preview's pixels take in turn (each wavelength for a whole
        // step of the range) see a narrow band's light, a light's and a colour spectrum's, all as bright as the sensor
        // sees it, whether one of their wavelengths lies in the band or two beside it
        TEST_METHOD(everyWideContextOfAOneChannelSensorSeesABandAsBrightAsItIs)
        {
            constexpr auto Contexts = 8;
            const auto band = std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::narrowBand(static_cast<Float>(850), static_cast<Float>(40))
            );
            for (const auto kind :
                 {spectral::Sensor::Silicon, spectral::Sensor::Infrared, spectral::Sensor::GalliumArsenideIntensifier})
            {
                const auto sensor = spectral::builtInSensor(kind);
                const auto& range = sensor->getRange();
                const auto brightness = sensor->brightnessOf(*band);
                Assert::IsTrue(brightness > static_cast<Float>(0.1), L"it sees the band", LINE_INFO());
                SceneShader::LightsCollection lights;
                lights.push_back(std::make_unique<LightInfo>(LightInfo::banded(band, Two<Float>())));
                for (auto i = 0; i < Contexts; ++i)
                {
                    const auto hero =
                        range.heroAt((static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(Contexts));
                    const SpectralContext context{
                        hero, Zero<RGBS>(), lights, range.step(), {band}, {NegativeOne<Float>()}, sensor.get()
                    };
                    const auto tolerance = static_cast<Float>(1e-4) * brightness;
                    Assert::AreEqual(
                        brightness, context.signal.brightnessOf(context.lightEmittance.front()) / Two<Float>(),
                        tolerance, L"the light", LINE_INFO()
                    );
                    Assert::AreEqual(
                        brightness, context.signal.brightnessOf(context.colorSpectrum(0)), tolerance,
                        L"the colour spectrum", LINE_INFO()
                    );
                    Assert::AreEqual(One<Float>(), context.lineConcentration, L"no lines apart", LINE_INFO());
                }
            }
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
            assertSpectraEqual(spectral::rgbToReflectance(rgb, spectral::upsamplingAt(context.wavelengths)),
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
            const auto expected = spectral::rgbToReflectance(colour, spectral::upsamplingAt(context.wavelengths));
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

        // A transmittance spectrum after a reference distance gives -reference / ln per wavelength: 0 opaque, 1 and
        // above clear (infinite), and the same lengths as the RGB path for a grey
        TEST_METHOD(absorptionLengthsOfATransmittanceSpectrum)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto reference = Two<Float>();
            const auto transmittance = spectral::Spectrum{Float8(
                Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.9), Zero<Float>(), One<Float>(),
                static_cast<Float>(1.2), static_cast<Float>(1e-3), static_cast<Float>(0.75)
            )};
            const auto lengths = context.absorptionLengthsOf(transmittance, reference);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto t = transmittance.data[lane];
                if (t <= Zero<Float>())
                {
                    Assert::AreEqual(Zero<Float>(), lengths.data[lane], L"opaque", LINE_INFO());
                }
                else if (t >= One<Float>())
                {
                    Assert::AreEqual(std::numeric_limits<Float>::infinity(), lengths.data[lane], L"clear", LINE_INFO());
                }
                else
                {
                    const auto expected = -reference / std::log(t);
                    Assert::AreEqual(expected, lengths.data[lane], static_cast<Float>(1e-5) * expected, L"the length",
                                     LINE_INFO());
                }
            }
            // a grey of 10 after 10 (lengths of 10) as the RGB path gives it
            const auto grey = context.absorptionLengthsOf(
                spectral::Spectrum::constant(std::exp(-One<Float>())), static_cast<Float>(10)
            );
            const auto rgb = context.absorptionLengthsFromRGB(zeroW(Float4(static_cast<Float>(10))));
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(rgb.data[lane], grey.data[lane], static_cast<Float>(1e-3), L"as RGB", LINE_INFO());
            }
        }

        TEST_METHOD(meanFreePathsFromRGBMatchesSpectralRgbToUnbounded)
        {
            const SpectralContext context{static_cast<Float>(512)};
            const auto rgb =
                Float4{static_cast<Float>(0.09), static_cast<Float>(0.045), static_cast<Float>(0.02), Zero<Float>()};
            assertSpectraEqual(spectral::rgbToUnbounded(rgb, spectral::upsamplingAt(context.wavelengths)),
                               context.meanFreePathsFromRGB(rgb).data, L"unbounded");
        }

        // Absorption lengths prepared once give what the RGB lengths give, bit for bit: opaque, clear, grey, coloured,
        // with a reference distance and without; prepared colours as the RGB's reflectance, mean free paths and light
        TEST_METHOD(preparedColoursGiveTheSameSpectra)
        {
            const SpectralContext context{static_cast<Float>(437)};
            const auto infinity = std::numeric_limits<Float>::infinity();
            for (const auto& lengths : {
                     Zero<Float4>(), zeroW(Float4(infinity)), zeroW(Float4(static_cast<Float>(10))),
                     Float4(static_cast<Float>(0.9), static_cast<Float>(0.35), static_cast<Float>(0.1), Zero<Float>()),
                     Float4(static_cast<Float>(0.9), static_cast<Float>(0.35), static_cast<Float>(0.1), Two<Float>()),
                     Float4(Zero<Float>(), infinity, One<Float>(), Zero<Float>()), OneW<Float4>()
                 })
            {
                const auto prepared = SpectralContext::absorptionColourOf(lengths);
                Assert::IsTrue(
                    allTrue(context.absorptionLengthsOfColour(prepared).data ==
                            context.absorptionLengthsFromRGB(lengths).data),
                    L"absorption lengths", LINE_INFO()
                );
            }
            const auto rgb =
                Float4{static_cast<Float>(0.09), static_cast<Float>(0.045), static_cast<Float>(0.02), Zero<Float>()};
            Assert::IsTrue(
                allTrue(
                    context.fromColour(spectral::reflectanceColour(rgb)).data == context.reflectanceFromRGB(rgb).data
                ),
                L"a reflectance", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(
                    context.fromColour(spectral::unboundedColour(rgb)).data == context.meanFreePathsFromRGB(rgb).data
                ),
                L"mean free paths", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(context.lightFromColour(spectral::unboundedColour(rgb)).data == context.fromRGB(rgb).data),
                L"a light", LINE_INFO()
            );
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
            lights.back()->gel =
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

        // The clamp's weights: 1 with RGB and thermal lights; with a line, its radiance per white light's of its
        // luminance inverted in the lane that holds it (a full render's stratum), 1 elsewhere; a line in one sub-sample
        // only where the bands are narrower than DELTA_LAMBDA
        TEST_METHOD(clampWeightsLowerTheLanesWhereALinePeaks)
        {
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>());
            lights.back()->emittance = One<RGBS>();
            lights.push_back(std::make_unique<LightInfo>(LightInfo::d65(static_cast<Float>(3))));
            const auto bandwidth = spectral::DELTA_LAMBDA / static_cast<Float>(9);
            const SpectralContext white{static_cast<Float>(407), RGBS{}, lights, bandwidth};
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(One<Float>(), white.clampWeights.data[lane], L"no banded light", LINE_INFO());
            }
            Assert::AreEqual(One<Float>(), white.lineConcentration, L"no line", LINE_INFO());

            const auto laser = spectral::CumulativeSpectrum::narrowBand(static_cast<Float>(532), Zero<Float>());
            lights.push_back(std::make_unique<LightInfo>(LightInfo::banded(
                std::make_shared<const spectral::CumulativeSpectrum>(laser), static_cast<Float>(3)
            )));
            // a full render's stratum around 532 nm (lane 3: 532.5), and the next one
            const SpectralContext lit{static_cast<Float>(382.5), RGBS{}, lights, bandwidth};
            const auto whiteOfLuminanceOne = lit.fromRGB(One<RGBS>().value);
            const auto expected = whiteOfLuminanceOne.data[3] / laser.meanAt(lit.wavelengths, bandwidth)[3];
            Assert::AreEqual(expected, lit.clampWeights.data[3], expected * static_cast<Float>(1e-5), L"the line's lane",
                             LINE_INFO());
            Assert::IsTrue(expected < static_cast<Float>(0.1), L"far above white", LINE_INFO());
            Assert::AreEqual(One<Float>(), lit.clampWeights.data[0], L"elsewhere", LINE_INFO());
            Assert::IsTrue(lit.lineConcentration > static_cast<Float>(8), L"in one sub-sample", LINE_INFO());
            const SpectralContext next{static_cast<Float>(382.5) + bandwidth, RGBS{}, lights, bandwidth};
            Assert::AreEqual(One<Float>(), next.clampWeights.data[3], L"not in the next stratum", LINE_INFO());
            const SpectralContext preview{static_cast<Float>(405), RGBS{}, lights};
            Assert::AreEqual(One<Float>(), preview.lineConcentration, L"over 50 nm", LINE_INFO());
            Assert::IsTrue(preview.clampWeights.data[3] < One<Float>(), L"a line still peaks over 50 nm", LINE_INFO());
        }

        // A spectrum's largest value weighed by visibility: a flat spectrum's value, a spectrum that peaks where the eye
        // sees little (a near grey's sigmoid spectrum at the ends of the range) by what it shows
        TEST_METHOD(visibleMaxWeighsTheWavelengthsByVisibility)
        {
            const auto marble = Float4(
                static_cast<Float>(0.7529), static_cast<Float>(0.7011), static_cast<Float>(0.6867), Zero<Float>()
            );
            auto peaks = Zero<Float>();
            for (auto step = 0; step < 50; ++step)
            {
                const SpectralContext context{static_cast<Float>(380 + step)};
                Assert::AreEqual(One<Float>(), spectral::spectralMax(context.visibility), L"the most visible", LINE_INFO());
                const auto flat = static_cast<Float>(0.6);
                Assert::AreEqual(flat, context.visibleMax(Float8(flat)), L"a flat spectrum", LINE_INFO());
                const auto deepRed = blend<false, false, false, false, false, false, false, true>(
                    Zero<Float8>(), One<Float8>()
                );
                Assert::IsTrue(
                    context.visibleMax(deepRed) < static_cast<Float>(0.01), L"only from 730 nm on", LINE_INFO()
                );
                const auto reflectance = spectral::rgbToReflectance(marble, context.upsampling);
                peaks = std::max(peaks, spectral::spectralMax(reflectance));
                const auto visible = context.visibleMax(reflectance);
                Assert::IsTrue(
                    visible > static_cast<Float>(0.68) && visible < static_cast<Float>(0.78), L"the marble",
                    LINE_INFO()
                );
            }
            Assert::IsTrue(peaks > static_cast<Float>(0.84), L"the marble's peak", LINE_INFO());
        }

        // The colour spectra are their means over the context's tents; an index beyond them is 1
        TEST_METHOD(colourSpectraAreTheirMeansAtTheWavelengths)
        {
            const auto measured = std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::measured(
                    static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})
                )
            );
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const std::vector<std::unique_ptr<LightInfo>> lights;
            const SpectralContext context{static_cast<Float>(437), RGBS{}, lights, Bandwidth, {measured}};
            assertSpectraEqual(
                measured->meanAt(context.wavelengths, Bandwidth), context.colorSpectrum(0).data, L"the means"
            );
            assertSpectraEqual(One<Float8>(), context.colorSpectrum(1).data, L"none beyond them");
            const SpectralContext without{static_cast<Float>(437), RGBS{}, lights, Bandwidth};
            assertSpectraEqual(One<Float8>(), without.colorSpectrum(0).data, L"none in the context");
        }

        // A measured gel lets its transmittance pass, over the tents as the light's spectrum, in place of its colour
        TEST_METHOD(aMeasuredGelFiltersTheLightByItsTransmittance)
        {
            const auto measured = std::make_shared<const spectral::CumulativeSpectrum>(
                spectral::CumulativeSpectrum::measured(
                    static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})
                )
            );
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(LightInfo::d65(Two<Float>())));
            lights.back()->gel =
                Float4{static_cast<Float>(0.9), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()};
            lights.back()->gelSpectrum = measured;
            const SpectralContext context{static_cast<Float>(437), RGBS{}, lights, Bandwidth};
            const auto expected = sampleEmitter(*lights[0], context.wavelengths, Bandwidth)
                * measured->meanAt(context.wavelengths, Bandwidth);
            assertSpectraEqual(expected.data, context.lightEmittance[0].data, L"the transmittance's means");
            assertSpectraEqual(expected.data, context.emittanceOf(*lights[0]).data, L"its glowing object's");
        }

        // A spot's mirrored hull reflects by its RGB's reflectance spectrum, or by a measured reflector's means over the
        // tents, within [0, 1]
        TEST_METHOD(aMeasuredReflectorReflectsByItsSpectrum)
        {
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const SpectralContext context{static_cast<Float>(437), Bandwidth};
            SpotLightGeometry spot;
            spot.hullReflectance =
                Float4{static_cast<Float>(0.9), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()};
            assertSpectraEqual(
                context.reflectanceFromRGB(spot.hullReflectance).data, context.hullReflectanceOf(spot).data, L"RGB"
            );
            spot.hullSpectrum = std::make_shared<const spectral::CumulativeSpectrum>(spectral::CumulativeSpectrum::measured(
                static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.4, 0.4})
            ));
            assertSpectraEqual(
                clamp(spot.hullSpectrum->meanAt(context.wavelengths, Bandwidth), Zero<Float8>(), One<Float8>()),
                context.hullReflectanceOf(spot).data, L"measured"
            );
        }

        // Any light's gel (not only a spot's) filters its spectrum, a banded one's means too
        TEST_METHOD(anyLightsGelFiltersItsSpectrum)
        {
            const auto gel =
                Float4{static_cast<Float>(0.2), static_cast<Float>(0.9), static_cast<Float>(0.3), Zero<Float>()};
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(LightInfo::banded(
                spectral::lampSpectrum(spectral::Lamp::F11), static_cast<Float>(3)
            )));
            lights.back()->gel = gel;
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const SpectralContext context{static_cast<Float>(437), RGBS{}, lights, Bandwidth};
            const auto expected = spectral::lampSpectrum(spectral::Lamp::F11)->meanAt(context.wavelengths, Bandwidth)
                * Float8(static_cast<Float>(3)) * context.reflectanceFromRGB(gel).data;
            assertSpectraEqual(expected, context.lightEmittance[0].data, L"the gel's share of the lamp's means");
            Assert::IsTrue(lights.back()->hasGel(), L"a gel", LINE_INFO());
            lights.back()->gel = zeroW(One<Float4>());
            Assert::IsFalse(lights.back()->hasGel(), L"no gel", LINE_INFO());
        }
    };
}
