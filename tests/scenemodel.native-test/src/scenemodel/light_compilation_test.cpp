#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include "changed_forms.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace scenemodel::test
{
    namespace
    {
        LightModel light(const LightType type)
        {
            LightModel model;
            model.type = type;
            model.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            model.color = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            model.brightness = Two<Float>();
            return model;
        }

        Float rgbLuminance(const Float4& rgb)
        {
            return luminance(convert<Float3>(rgb));
        }

        Float radians(const Float degrees)
        {
            return degrees * Pi<Float>() / static_cast<Float>(180);
        }

        // A profile of LM-63-2002 with the luminous opening (width, length and height in metres) and the candela
        // table (its vertical angles, one horizontal angle, its values)
        std::shared_ptr<const raytracer::PhotometricProfile>
        profileOf(const std::string& opening, const std::string& table)
        {
            return std::make_shared<const raytracer::PhotometricProfile>(*raytracer::PhotometricProfile::parse(
                "IESNA:LM-63-2002\nTILT=NONE\n1 1000 1 3 1 1 2 " + opening + "\n1 1 100\n" + table
            ));
        }

        // A panel 0.3 wide and 1.2 long that lights one side, a disc 0.4 across that lights both, a point
        constexpr auto Downwards = "0 45 90\n0\n10 5 0\n";
        constexpr auto Around = "0 90 180\n0\n10 5 2\n";
    }

    TEST_CLASS (LightCompilationTest)
    {
        public
        :
        TEST_METHOD(unitLuminanceColorKeepsTheChromaticity)
        {
            const auto unit = unitLuminanceColor(Color::linearSRGB(Two<Float>(), One<Float>(), Half<Float>()));
            Assert::AreEqual(One<Float>(), luminance(unit), static_cast<Float>(1e-5), L"luminance 1", LINE_INFO());
            Assert::AreEqual(Two<Float>(), unit[0] / unit[1], static_cast<Float>(1e-5), L"ratios kept", LINE_INFO());
            const auto black = unitLuminanceColor(Color::grey(Zero<Float>()));
            Assert::AreEqual(Zero<Float>(), black[0] + black[1] + black[2], L"black stays black", LINE_INFO());
        }

        TEST_METHOD(emittingAreaSumsTheGlowingFaces)
        {
            const Float3 size{Two<Float>(), static_cast<Float>(3), static_cast<Float>(4)};
            Assert::AreEqual(
                static_cast<Float>(2 * (12 + 8 + 6)),
                emittingArea(size, LightModel::AllFaces), static_cast<Float>(1e-5), L"all", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(8), emittingArea(size, LightModel::faceBit(1, false)), static_cast<Float>(1e-5),
                L"-y: x by z", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), emittingArea(size, 0u), L"none", LINE_INFO());
        }

        TEST_METHOD(pointLightEmitsPiTimesItsBrightness)
        {
            const auto info = compileLight(light(LightType::Point));
            Assert::IsTrue(info.kind == raytracer::EmitterKind::RGB, L"RGB kind", LINE_INFO());
            Assert::AreEqual(
                Two<Float>() * Pi<Float>(), rgbLuminance(info.emittance.rgb()), static_cast<Float>(1e-4), L"intensity",
                LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), x(info.position), L"position", LINE_INFO());
            Assert::AreEqual(One<Float>(), w(info.position), L"a point", LINE_INFO());
            Assert::IsFalse(info.isBox(), L"no box", LINE_INFO());
            Assert::IsFalse(info.isDirectional(), L"not directional", LINE_INFO());
        }

        TEST_METHOD(spectralColoursKeepTheirSpectrum)
        {
            auto model = light(LightType::Point);
            model.color = Color::blackbody(static_cast<Float>(3000));
            const auto info = compileLight(model);
            const auto expected = raytracer::LightInfo::blackbody(static_cast<Float>(3000), Two<Float>() * Pi<Float>());
            Assert::IsTrue(info.kind == raytracer::EmitterKind::Blackbody, L"kind", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3000), info.temperatureKelvin, L"temperature", LINE_INFO());
            Assert::AreEqual(expected.intensity, info.intensity, L"intensity", LINE_INFO());
            model.color = Color::illuminant(ColorSpace::IlluminantA);
            Assert::IsTrue(compileLight(model).kind == raytracer::EmitterKind::IlluminantA, L"A", LINE_INFO());
        }

        TEST_METHOD(sphereLightsGlowWithTheirIntensityOverTheirCrossSection)
        {
            auto model = light(LightType::Sphere);
            model.radius = Half<Float>();
            const auto info = compileLight(model);
            Assert::AreEqual(Half<Float>(), info.radius, L"radius", LINE_INFO());
            const auto intensity = rgbLuminance(info.emittance.rgb());
            Assert::AreEqual(
                intensity / (Pi<Float>() * static_cast<Float>(0.25)), rgbLuminance(emitterRadiance(model)),
                static_cast<Float>(1e-4), L"radiance", LINE_INFO()
            );

            // resizing keeps the light: the same intensity, a dimmer glow
            model.radius = One<Float>();
            Assert::AreEqual(intensity, rgbLuminance(compileLight(model).emittance.rgb()), static_cast<Float>(1e-4),
                             L"intensity kept", LINE_INFO());
        }

        TEST_METHOD(boxLightsSpreadAPointLightsLightOverTheirFaces)
        {
            auto model = light(LightType::Box);
            model.size = Float3(Two<Float>(), Half<Float>(), One<Float>());
            model.rotation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(90));
            model.emittingFaces = LightModel::faceBit(1, false);
            const auto info = compileLight(model);
            Assert::IsTrue(info.isBox(), L"a box", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(info.halfExtents), L"half extents", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), y(info.halfExtents), L"half extents", LINE_INFO());
            Assert::AreEqual(model.emittingFaces, info.emittingFaces, L"faces", LINE_INFO());
            // rotated by 90 degrees about z: the box's x axis along y
            const auto xAxis = info.orientation * OneX<Float4>();
            Assert::AreEqual(One<Float>(), y(xAxis), static_cast<Float>(1e-6), L"orientation", LINE_INFO());

            // the radiance times pi times the area is a point light's power, 4 pi times its intensity
            const auto radiance = rgbLuminance(info.emittance.rgb());
            const auto area = emittingArea(model.size, model.emittingFaces);
            Assert::AreEqual(
                static_cast<Float>(4) * Pi<Float>() * (Pi<Float>() * Two<Float>()), Pi<Float>() * radiance * area,
                static_cast<Float>(1e-3), L"power", LINE_INFO()
            );
            Assert::AreEqual(
                radiance, rgbLuminance(emitterRadiance(model)), static_cast<Float>(1e-4), L"its glow", LINE_INFO()
            );

            // resizing keeps the power
            model.size = Float3(static_cast<Float>(4), Half<Float>(), Two<Float>());
            const auto resized = rgbLuminance(compileLight(model).emittance.rgb());
            Assert::AreEqual(
                radiance * area, resized * emittingArea(model.size, model.emittingFaces), static_cast<Float>(1e-3),
                L"power kept", LINE_INFO()
            );
        }

        TEST_METHOD(directionalLightsNormalizeTheirDirection)
        {
            auto model = light(LightType::Directional);
            model.direction = Float3(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(4));
            model.angularRadius = static_cast<Float>(180);
            const auto info = compileLight(model);
            Assert::IsTrue(info.isDirectional(), L"directional", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.6), y(info.direction), static_cast<Float>(1e-6), L"normalized", LINE_INFO()
            );
            Assert::AreEqual(Pi<Float>(), info.angularRadius(), static_cast<Float>(1e-6), L"radians", LINE_INFO());
            Assert::AreEqual(
                Two<Float>() * Pi<Float>(), rgbLuminance(info.emittance.rgb()), static_cast<Float>(1e-4), L"irradiance",
                LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), rgbLuminance(emitterRadiance(model)), L"no glow", LINE_INFO());
        }

        TEST_METHOD(directionalLightsShowTheirDiscWhereTheyHaveOne)
        {
            auto model = light(LightType::Directional);
            model.angularRadius = static_cast<Float>(2);
            Assert::IsFalse(compileLight(model).showsDisc, L"not by default", LINE_INFO());
            model.showsDisc = true;
            Assert::IsTrue(compileLight(model).showsDisc, L"a sun", LINE_INFO());
            model.angularRadius = Zero<Float>();
            Assert::IsFalse(compileLight(model).showsDisc, L"without an angular radius", LINE_INFO());
        }

        TEST_METHOD(ambientRadianceIsItsBrightness)
        {
            const AmbientLightModel ambient{
                Color::linearSRGB(One<Float>(), Zero<Float>(), Zero<Float>()), Half<Float>()
            };
            const auto radiance = ambientRadiance(ambient);
            Assert::AreEqual(
                Half<Float>(), rgbLuminance(radiance), static_cast<Float>(1e-5), L"luminance", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), y(radiance), L"red only", LINE_INFO());
        }

        TEST_METHOD(spotLightEmitsItsBrightnessOverItsEmittersArea)
        {
            auto model = light(LightType::Spot);
            model.target = Float3(One<Float>(), Zero<Float>(), static_cast<Float>(3));
            model.spot.emitter = {SpotOutlineShape::Disc, static_cast<Float>(0.1), Float2(static_cast<Float>(0.2))};
            const auto info = compileLight(model);
            Assert::IsTrue(info.isSpot(), L"a spot", LINE_INFO());
            Assert::IsFalse(
                info.isBox() || info.isDirectional() || info.radius > Zero<Float>(), L"nothing else", LINE_INFO()
            );
            // its intensity along the axis, radiance times area, is a point light's of its brightness
            const auto area = Pi<Float>() * static_cast<Float>(0.01);
            Assert::AreEqual(
                Two<Float>() * Pi<Float>(), rgbLuminance(info.emittance.rgb()) * area, static_cast<Float>(1e-3),
                L"radiance", LINE_INFO()
            );
            Assert::AreEqual(Two<Float>(), y(info.position), L"the shutter's center", LINE_INFO());
            Assert::AreEqual(One<Float>(), w(info.position), L"a point", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), length3(info.spot->axis + OneY<Float4>()), static_cast<Float>(1e-6), L"aimed down",
                LINE_INFO()
            );

            model.spot.emitter = {
                SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.2), Zero<Float>())
            };
            Assert::AreEqual(
                Two<Float>() * Pi<Float>(), rgbLuminance(compileLight(model).emittance.rgb()), static_cast<Float>(1e-4),
                L"a point emitter's intensity", LINE_INFO()
            );
        }

        TEST_METHOD(spotFrameAimsAtTheTargetLevelWithTheHorizonAndRolls)
        {
            auto model = light(LightType::Spot);
            model.position = OneY<Float3>();
            model.target = Float3(Zero<Float>(), One<Float>(), NegativeTwo<Float>());
            auto spot = compileSpot(model);
            Assert::AreEqual(
                Zero<Float>(), length3(spot.axis + OneZ<Float4>()), static_cast<Float>(1e-6), L"towards the target",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), length3(spot.tangentU + OneX<Float4>()), static_cast<Float>(1e-6), L"u level",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), length3(spot.tangentV - OneY<Float4>()), static_cast<Float>(1e-6), L"v up", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), length3(cross3(spot.tangentU, spot.tangentV) - spot.axis), static_cast<Float>(1e-6),
                L"u x v", LINE_INFO()
            );

            model.roll = static_cast<Float>(90);
            spot = compileSpot(model);
            Assert::AreEqual(
                Zero<Float>(), length3(spot.tangentU - OneY<Float4>()), static_cast<Float>(1e-6), L"u rolled up",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), length3(spot.tangentV - OneX<Float4>()), static_cast<Float>(1e-6), L"v rolled",
                LINE_INFO()
            );

            model.roll = Zero<Float>();
            model.target = Float3(Zero<Float>(), NegativeOne<Float>(), Zero<Float>());
            spot = compileSpot(model);
            Assert::AreEqual(
                Zero<Float>(), length3(spot.tangentU + OneX<Float4>()), static_cast<Float>(1e-6),
                L"straight down: u along -x", LINE_INFO()
            );
            model.target = model.position;
            Assert::AreEqual(
                Zero<Float>(), length3(compileSpot(model).axis + OneY<Float4>()), static_cast<Float>(1e-6),
                L"no target: down", LINE_INFO()
            );
        }

        TEST_METHOD(spotSizesAreHalved)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter = {
                SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.2), static_cast<Float>(0.1))
            };
            model.spot.shutter = {SpotOutlineShape::Disc, static_cast<Float>(0.15), One<Float2>()};
            model.spot.length = static_cast<Float>(0.3);
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.emitterShape == raytracer::SpotShape::Rectangle, L"a rectangle", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), x(spot.emitterHalfSize), L"half its u", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.05), y(spot.emitterHalfSize), L"half its v", LINE_INFO());
            Assert::IsTrue(spot.shutterShape == raytracer::SpotShape::Disc, L"a disc", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), x(spot.shutterHalfSize), L"its radius", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), spot.length, L"length", LINE_INFO());
        }

        TEST_METHOD(spotLensFocusesTheEmittersOutlineAtItsFocus)
        {
            auto model = light(LightType::Spot);
            model.spot.length = static_cast<Float>(0.2);
            Assert::AreEqual(Zero<Float>(), compileSpot(model).lensPower, L"no lens", LINE_INFO());
            model.spot.focus = Two<Float>();
            // 1 / f = 1 / length + 1 / focus
            Assert::AreEqual(
                static_cast<Float>(5.5), compileSpot(model).lensPower, static_cast<Float>(1e-5), L"its power",
                LINE_INFO()
            );
            // tilted with the shutter, its distances count along its normal: the emitter's center length behind it
            // focuses at the focus along the axis
            model.spot.tilt = Float2(static_cast<Float>(20), Zero<Float>());
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.tilted(), L"tilted", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(5.5) / std::cos(radians(static_cast<Float>(20))), spot.lensPower,
                static_cast<Float>(1e-4), L"its power", LINE_INFO()
            );
        }

        TEST_METHOD(spotBarnDoorsAreHalved)
        {
            auto model = light(LightType::Spot);
            Assert::IsFalse(compileSpot(model).hasBarnDoors(), L"none", LINE_INFO());
            model.spot.barnDoors =
                SpotBarnDoorsModel{Float2(static_cast<Float>(0.3), static_cast<Float>(0.2)), static_cast<Float>(0.1)};
            const auto spot = compileSpot(model);
            Assert::AreEqual(
                static_cast<Float>(0.15), x(spot.barnDoorHalfSize), static_cast<Float>(1e-6), L"half its u", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.1), y(spot.barnDoorHalfSize), static_cast<Float>(1e-6), L"half its v", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(0.1), spot.barnDoorDistance, L"its distance", LINE_INFO());
        }

        TEST_METHOD(spotTiltTurnsTheShutterInFrontOfTheEmitter)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter = {SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.1))};
            model.spot.shutter = {
                SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.3), static_cast<Float>(0.2))
            };
            model.spot.length = static_cast<Float>(0.2);
            model.spot.tilt = Float2(static_cast<Float>(20), static_cast<Float>(-10));
            const auto tilted = compileSpot(model).shutterTilt;
            const auto expected = Float4(
                std::cos(radians(static_cast<Float>(20))), std::sin(radians(static_cast<Float>(20))),
                std::cos(radians(static_cast<Float>(-10))), std::sin(radians(static_cast<Float>(-10)))
            );
            Assert::AreEqual(
                Zero<Float>(), length3(tilted - expected) + vectorization::abs(w(tilted) - w(expected)),
                static_cast<Float>(1e-6), L"as given", LINE_INFO()
            );

            // too steep for the length: turned less, its corners in front of the emitter's plane
            model.spot.tilt = Float2(static_cast<Float>(80), Zero<Float>());
            const auto steep = compileSpot(model);
            Assert::IsTrue(steep.tilted(), L"still tilted", LINE_INFO());
            Assert::IsTrue(
                y(steep.shutterTilt) > Zero<Float>()
                    && y(steep.shutterTilt) < std::sin(radians(static_cast<Float>(80))),
                L"less", LINE_INFO()
            );
            for (const auto u : raytracer::floatArray({-0.15, 0.15}))
            {
                for (const auto v : raytracer::floatArray({-0.1, 0.1}))
                {
                    const auto corner = steep.shutterTangentU() * u + steep.shutterTangentV() * v;
                    Assert::IsTrue(dot3(corner, steep.axis) > -steep.length, L"in front of the emitter", LINE_INFO());
                }
            }
        }

        // A lamp or a narrow band emits its spectrum as bands at the brightness; any light's gel is its transmission
        TEST_METHOD(lampsBandsAndGelsCompile)
        {
            auto model = light(LightType::Point);
            model.color = Color::ofLamp(raytracer::spectral::Lamp::HP1);
            model.brightness = static_cast<Float>(3);
            const auto lamp = compileLight(model);
            Assert::IsTrue(lamp.kind == raytracer::EmitterKind::Banded, L"banded", LINE_INFO());
            Assert::IsTrue(lamp.bands == raytracer::spectral::lampSpectrum(raytracer::spectral::Lamp::HP1),
                           L"the lamp's spectrum", LINE_INFO());
            // its brightness's luminance over a full render's 9 sub-samples, as an sRGB white light of it emits
            const auto luminance = [](const raytracer::LightInfo& info)
            {
                constexpr ASizeT Strata = 9;
                const auto width = raytracer::spectral::DELTA_LAMBDA / static_cast<Float>(Strata);
                auto sum = Zero<Float>();
                for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum)
                {
                    const auto hero =
                        raytracer::spectral::LAMBDA_MIN + (static_cast<Float>(stratum) + Half<Float>()) * width;
                    const auto spectrum =
                        raytracer::sampleEmitter(info, raytracer::spectral::wavelengthsAt(hero), width);
                    sum += y(raytracer::spectral::spectrumToXYZ(spectrum, raytracer::spectral::makeXYZContext(hero)));
                }
                return sum / static_cast<Float>(Strata);
            };
            auto white = model;
            white.color = Color::grey(One<Float>());
            const auto emitted = x(compileLight(white).emittance.value);
            Assert::AreEqual(
                emitted, lamp.intensity, static_cast<Float>(1e-5) * emitted, L"the intensity", LINE_INFO()
            );
            Assert::AreEqual(emitted, luminance(lamp), static_cast<Float>(0.01) * emitted, L"its luminance",
                             LINE_INFO());
            Assert::IsFalse(lamp.hasGel(), L"no gel", LINE_INFO());

            model.color = Color::narrowBand(static_cast<Float>(630), static_cast<Float>(18));
            const auto band = compileLight(model);
            Assert::IsTrue(
                band.kind == raytracer::EmitterKind::Banded && band.bands != nullptr, L"a band", LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), y(band.bands->xyz()), static_cast<Float>(1e-4), L"luminance 1",
                             LINE_INFO());

            // a gel on a sphere light: in its light and in its glow
            auto sphere = light(LightType::Sphere);
            const auto plain = emitterRadiance(sphere);
            sphere.gel = Color::linearSRGB(Half<Float>(), static_cast<Float>(0.25), Zero<Float>());
            const auto filtered = compileLight(sphere);
            Assert::IsTrue(filtered.hasGel(), L"a gel", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), y(filtered.gel), static_cast<Float>(1e-6), L"green",
                             LINE_INFO());
            const auto glow = emitterRadiance(sphere);
            Assert::AreEqual(Half<Float>() * x(plain), x(glow), static_cast<Float>(1e-5) * x(plain), L"half the red",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(glow), L"no blue", LINE_INFO());
        }

        // A light of a measured spectrum emits D65 through it, banded at luminance 1; a measured gel its transmittance,
        // its colour the gel's RGB
        TEST_METHOD(measuredColoursAndGelsCompile)
        {
            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            const auto table = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            });
            auto model = light(LightType::Point);
            model.color = Color::ofSpectrum(table);
            const auto compiled = compileLight(model);
            Assert::IsTrue(compiled.kind == raytracer::EmitterKind::Banded && compiled.bands, L"banded", LINE_INFO());
            const auto xyz = compiled.bands->xyz();
            Assert::AreEqual(One<Float>(), y(xyz), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            const auto colour = xyzToXyY(spectrumXYZ(*table));
            Assert::AreEqual(x(colour), x(xyz) / (x(xyz) + y(xyz) + z(xyz)), static_cast<Float>(1e-3), L"its x",
                             LINE_INFO());
            Assert::IsNull(compiled.gelSpectrum.get(), L"no gel", LINE_INFO());

            auto gelled = light(LightType::Sphere);
            gelled.gel = Color::ofSpectrum(table);
            const auto filtered = compileLight(gelled);
            Assert::IsNotNull(filtered.gelSpectrum.get(), L"a measured gel", LINE_INFO());
            const auto wavelengths = raytracer::spectral::wavelengthsAt(static_cast<Float>(400));
            Assert::AreEqual(
                static_cast<Float>(0.8), filtered.gelSpectrum->meanAt(wavelengths, One<Float>())[3],
                static_cast<Float>(1e-3), L"its transmittance at 550 nm", LINE_INFO()
            );
            const auto rgb = toLinearSRGB(*gelled.gel);
            Assert::AreEqual(y(rgb), y(filtered.gel), static_cast<Float>(1e-6), L"its colour", LINE_INFO());
        }

        // A light of a measured emission emits the table as it is, banded at luminance 1, in its colour
        TEST_METHOD(measuredEmissionsCompile)
        {
            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            const auto table = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            });
            auto model = light(LightType::Sphere);
            model.color = Color::ofEmission(table);
            model.brightness = Two<Float>();
            const auto compiled = compileLight(model);
            Assert::IsTrue(compiled.kind == raytracer::EmitterKind::Banded && compiled.bands, L"banded", LINE_INFO());
            const auto xyz = compiled.bands->xyz();
            Assert::AreEqual(One<Float>(), y(xyz), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            const auto colour = xyzToXyY(emissionXYZ(*table));
            Assert::AreEqual(x(colour), x(xyz) / (x(xyz) + y(xyz) + z(xyz)), static_cast<Float>(1e-4), L"its x",
                             LINE_INFO());
            // the table's proportions: 480 and 630 nm, 0.52 and 0.82 of it
            const auto means = compiled.bands->meanAt(raytracer::spectral::wavelengthsAt(static_cast<Float>(380)),
                                                      static_cast<Float>(5));
            Assert::AreEqual(static_cast<Float>(0.82) / static_cast<Float>(0.52), means[5] / means[2],
                             static_cast<Float>(1e-3), L"as it is", LINE_INFO());
            // as bright as a band of the brightness
            auto band = model;
            band.color = Color::narrowBand(static_cast<Float>(550), static_cast<Float>(20));
            Assert::AreEqual(compileLight(band).intensity, compiled.intensity, L"its brightness", LINE_INFO());
        }

        TEST_METHOD(spotGelAndGoboCompile)
        {
            auto model = light(LightType::Spot);
            model.spot.emitter.radius = static_cast<Float>(0.01);
            Assert::IsFalse(compileLight(model).hasGel(), L"no gel", LINE_INFO());
            model.gel = Color::linearSRGB(OneHalf<Float>(), Half<Float>(), Zero<Float>());
            const auto gel = compileLight(model).gel;
            Assert::AreEqual(One<Float>(), x(gel), L"at most 1", LINE_INFO());
            Assert::AreEqual(Half<Float>(), y(gel), static_cast<Float>(1e-6), L"green", LINE_INFO());
            // the opening's colour and the on-axis readout take it
            const auto plain = emitterRadiance(light(LightType::Spot));
            Assert::IsTrue(
                z(emitterRadiance(model)) == Zero<Float>() && z(plain) > Zero<Float>(), L"no blue", LINE_INFO()
            );
            model.gel.reset();
            const auto unfiltered = spotAxisBrightness(model);
            model.gel = Color::linearSRGB(Half<Float>(), Half<Float>(), Half<Float>());
            Assert::AreEqual(
                Half<Float>() * unfiltered, spotAxisBrightness(model), static_cast<Float>(1e-3) * unfiltered,
                L"half the light", LINE_INFO()
            );

            model.spot.gobo = SpotGoboModel{"window", GoboPlane::Shutter, static_cast<Float>(90)};
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.goboPlane == raytracer::SpotGoboPlane::Shutter, L"its plane", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x(spot.goboTurn), static_cast<Float>(1e-6), L"turned: cos 90", LINE_INFO());
            Assert::AreEqual(One<Float>(), y(spot.goboTurn), static_cast<Float>(1e-6), L"sin 90", LINE_INFO());
            Assert::IsFalse(spot.hasGobo(), L"its image comes from the resources", LINE_INFO());
        }

        TEST_METHOD(spotAxisBrightnessTakesTheGobosShare)
        {
            // a gobo of one colour all over: white light's luminance through it; for an emitter with an area and a
            // point
            const auto gobo = [](const Float4& color)
            {
                auto image = std::make_unique<raytracer::HDRImage>(Size2(2, 2));
                for (ASizeT index = 0; index < 4; ++index)
                {
                    (*image)[index] = color;
                }
                return std::make_shared<const raytracer::SpotGobo>(std::move(image));
            };
            const auto grey = gobo(zeroW(Float4(static_cast<Float>(0.25))));
            const auto green = gobo(Float4(Zero<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>()));
            for (const auto radius : raytracer::floatArray({0.02, 0.0}))
            {
                auto model = light(LightType::Spot);
                model.color = Color::linearSRGB(One<Float>(), One<Float>(), One<Float>());
                model.spot.emitter.radius = radius;
                const auto open = spotAxisBrightness(model);
                Assert::AreEqual(
                    open, spotAxisBrightness(model, grey), Zero<Float>(), L"not one of the model", LINE_INFO()
                );
                model.spot.gobo = SpotGoboModel{"window", GoboPlane::Gate, Zero<Float>()};
                Assert::AreEqual(open, spotAxisBrightness(model), Zero<Float>(), L"its image not given", LINE_INFO());
                Assert::AreEqual(
                    static_cast<Float>(0.25) * open, spotAxisBrightness(model, grey), static_cast<Float>(2e-3) * open,
                    L"a quarter", LINE_INFO()
                );
                Assert::AreEqual(Half<Float>() * luminance(OneY<Float3>()) * open, spotAxisBrightness(model, green),
                                 static_cast<Float>(2e-3) * open, L"the green's share of the luminance", LINE_INFO());
            }
        }

        TEST_METHOD(spotReflectorLinesTheHullWithAMirror)
        {
            auto model = light(LightType::Spot);
            Assert::IsFalse(compileSpot(model).hasReflector(), L"a black hull", LINE_INFO());
            model.spot.reflector =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.8), OneHalf<Float>());
            const auto spot = compileSpot(model);
            Assert::IsTrue(spot.hasReflector(), L"mirrored", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.8), y(spot.hullReflectance), static_cast<Float>(1e-6), L"its reflectance",
                LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), z(spot.hullReflectance), L"at most 1", LINE_INFO());
            Assert::IsFalse(spot.mirrorImages(), L"discs: traced", LINE_INFO());
            model.spot.emitter = {SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.04))};
            model.spot.shutter = {SpotOutlineShape::Rectangle, Zero<Float>(), Float2(static_cast<Float>(0.2))};
            Assert::IsTrue(compileSpot(model).mirrorImages(), L"rectangles: mirror images", LINE_INFO());
            model.spot.emitter.size = Float2(Zero<Float>(), static_cast<Float>(0.04));
            Assert::IsFalse(compileSpot(model).hasReflector(), L"a point emitter's walls reflect nothing", LINE_INFO());
        }

        TEST_METHOD(discAndTubeLightsSpreadAPointLightsLightOverTheirArea)
        {
            // a disc turned 90 degrees about x: its front along +z; brightness 2 over one side's area
            auto disc = light(LightType::Disc);
            disc.radius = Half<Float>();
            disc.rotation = Float3(static_cast<Float>(90), Zero<Float>(), Zero<Float>());
            const auto info = compileLight(disc);
            Assert::IsTrue(info.isShape(), L"a shape", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), length3(info.shape->axis - OneZ<Float4>()), static_cast<Float>(1e-6), L"its front",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), length3(cross3(info.shape->tangentU, info.shape->tangentV) - info.shape->axis),
                static_cast<Float>(1e-6), L"u x v", LINE_INFO()
            );
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() * static_cast<Float>(4) / (Pi<Float>() * static_cast<Float>(0.25)),
                emittedLuminance(disc), static_cast<Float>(1e-4), L"one side", LINE_INFO()
            );
            disc.twoSided = true;
            Assert::AreEqual(
                static_cast<Float>(16), emittedLuminance(disc), static_cast<Float>(1e-4), L"both sides", LINE_INFO()
            );

            auto tube = light(LightType::Tube);
            tube.radius = static_cast<Float>(0.1);
            tube.length = Two<Float>();
            const auto shape = compileLight(tube).shape;
            Assert::IsTrue(shape->kind == raytracer::ShapeLightKind::Tube, L"a tube", LINE_INFO());
            Assert::AreEqual(One<Float>(), shape->halfLength, L"half its length", LINE_INFO());
            const auto area = Two<Float>() * Pi<Float>() * static_cast<Float>(0.1) * static_cast<Float>(2.1);
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() * static_cast<Float>(4) / area, emittedLuminance(tube),
                static_cast<Float>(1e-4), L"side and caps", LINE_INFO()
            );
            Assert::IsTrue(x(emitterRadiance(tube)) > Zero<Float>(), L"it glows", LINE_INFO());
        }

        TEST_METHOD(formLightsSpreadAPointLightsLightOverTheirForm)
        {
            // a ring of radius 0.5 (tube 0.05), turned to face along z, at the model's position
            auto ring = light(LightType::Form);
            ring.form = FormModel::of(FormKind::Torus);
            ring.form.tubeRadius = static_cast<Float>(0.1);
            ring.scale = Half<Float3>();
            ring.rotation = Float3(static_cast<Float>(90), Zero<Float>(), Zero<Float>());
            const auto info = compileLight(ring);
            Assert::IsTrue(info.isForm(), L"a form", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(),
                length3(info.position - Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), One<Float>())),
                L"its center", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(),
                length3(
                    info.form->model * OneY<Float4>()
                    - Float4(Zero<Float>(), Zero<Float>(), Half<Float>(), Zero<Float>())
                ),
                static_cast<Float>(1e-6), L"scaled, then turned", LINE_INFO()
            );
            const auto ringLuminance = Pi<Float>() * Two<Float>() * static_cast<Float>(4) / info.form->emittingArea;
            Assert::AreEqual(
                ringLuminance, emittedLuminance(ring), static_cast<Float>(1e-3), L"over its glowing area", LINE_INFO()
            );
            Assert::AreEqual(
                ringLuminance, rgbLuminance(info.emittance.rgb()), static_cast<Float>(1e-3), L"its radiance",
                LINE_INFO()
            );
            Assert::AreEqual(
                ringLuminance, rgbLuminance(emitterRadiance(ring)), static_cast<Float>(1e-3), L"its glow", LINE_INFO()
            );
            // 4 pi^2 0.45 0.05, less what it shines at itself
            const auto area =
                static_cast<Float>(4) * Pi<Float>() * Pi<Float>() * static_cast<Float>(0.45) * static_cast<Float>(0.05);
            Assert::IsTrue(
                info.form->emittingArea < area && info.form->emittingArea > static_cast<Float>(0.9) * area, L"its area",
                LINE_INFO()
            );

            // a disc's front alone, and a box as the box light
            auto disc = light(LightType::Form);
            disc.form = FormModel::of(FormKind::Disc);
            disc.scale = Float3(Half<Float>(), One<Float>(), Half<Float>());
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() * static_cast<Float>(4) / (Pi<Float>() * static_cast<Float>(0.25)),
                emittedLuminance(disc), static_cast<Float>(2e-2), L"as the disc light", LINE_INFO()
            );
            auto box = light(LightType::Form);
            box.form = FormModel::of(FormKind::Box);
            box.scale = Float3(Half<Float>(), static_cast<Float>(0.25), Half<Float>());
            auto boxLight = light(LightType::Box);
            boxLight.size = Float3(One<Float>(), Half<Float>(), One<Float>());
            Assert::AreEqual(
                emittedLuminance(boxLight), emittedLuminance(box), static_cast<Float>(1e-3), L"as the box light",
                LINE_INFO()
            );
        }

        // Whether the form or one of its operands is a mesh
        static bool namesMesh(const FormModel& form)
        {
            auto names = form.kind == FormKind::Mesh;
            for (const auto* operands : {&form.operands, &form.cutouts})
            {
                for (const auto& operand : *operands)
                {
                    names = names || namesMesh(operand.form);
                }
            }
            return names;
        }

        TEST_METHOD(everyFormButThePlaneIsALight)
        {
            for (const auto& form : plainAndChangedForms())
            {
                auto model = light(LightType::Form);
                model.form = form;
                const auto info = compileLight(model);
                // (nor a landscape, a tree or a CSG form whose operands name meshes, without the meshes)
                const auto plane =
                    form.kind == FormKind::Plane || isGenerated(form)
                    || (form.kind != FormKind::Mesh && namesMesh(form));
                Assert::AreEqual(!plane, info.isForm(), L"its form", LINE_INFO());
                Assert::AreEqual(!plane, rgbLuminance(info.emittance.rgb()) > Zero<Float>(), L"its light", LINE_INFO());
                Assert::AreEqual(
                    !plane, rgbLuminance(emitterRadiance(model)) > Zero<Float>(), L"its glow", LINE_INFO()
                );
                model.scale = Zero<Float3>();
                Assert::IsTrue(std::isfinite(emittedLuminance(model)), L"of hardly any size", LINE_INFO());
            }
        }

        TEST_METHOD(csgFormLightsTakeTheMeshesTheirOperandsName)
        {
            const auto cube = raytracer::Mesh::buildCubeMesh();
            const MeshLookup meshes = [&cube](const FormModel& form)
            {
                return form.mesh == "cube" ? cube.get() : nullptr;
            };
            // a cube with a ball on a corner
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::CSG);
            model.form.operation = raytracer::CSGOperation::Union;
            model.form.operands[0].form = FormModel::of(FormKind::Mesh);
            model.form.operands[0].form.mesh = "cube";
            Assert::IsFalse(compileLight(model).isForm(), L"no mesh, no light", LINE_INFO());
            const auto info = compileLight(model, nullptr, meshes);
            Assert::IsTrue(info.isForm(), L"with its mesh", LINE_INFO());
            Assert::IsTrue(rgbLuminance(info.emittance.rgb()) > Zero<Float>(), L"its light", LINE_INFO());
            Assert::IsTrue(
                rgbLuminance(emitterRadiance(model, nullptr, meshes)) > Zero<Float>(), L"its glow", LINE_INFO()
            );
            // the light of a point light, spread over the area it shows
            Assert::AreEqual(
                Pi<Float>() * model.brightness * static_cast<Float>(4) / info.form->emittingArea,
                emittedLuminance(model, nullptr, meshes), static_cast<Float>(1e-3), L"its luminance", LINE_INFO()
            );

            // one that has no end is no light
            model.form.operands[0].form = FormModel::of(FormKind::Plane);
            Assert::IsFalse(compileLight(model, nullptr, meshes).isForm(), L"not finite", LINE_INFO());
        }

        TEST_METHOD(aCSGLayerIsALightWhereFacetsStandForItsSurface)
        {
            // the perforated plate: its 16 holes take more facets than a light weighs one by one (a tree of them), 4
            // don't
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::CSGLayer);
            const auto fine = compileLight(model);
            Assert::IsTrue(fine.isForm(), L"4 x 4 holes", LINE_INFO());
            Assert::IsTrue(
                std::holds_alternative<raytracer::FacetTreeEmitter>(fine.form->emitter), L"a tree", LINE_INFO()
            );
            Assert::IsTrue(rgbLuminance(fine.emittance.rgb()) > Zero<Float>(), L"its light", LINE_INFO());
            auto& holes = model.form.cutouts.front();
            holes.count = {2, 1, 2};
            holes.spacing = Float3(One<Float>(), Zero<Float>(), One<Float>());
            holes.placement.scale = Float3(static_cast<Float>(0.3));
            const auto info = compileLight(model);
            Assert::IsTrue(info.isForm(), L"2 x 2 holes", LINE_INFO());
            Assert::IsTrue(
                std::holds_alternative<raytracer::FacetEmitter>(info.form->emitter), L"its facets", LINE_INFO()
            );
            Assert::IsTrue(rgbLuminance(info.emittance.rgb()) > Zero<Float>(), L"its light", LINE_INFO());
        }

        TEST_METHOD(aCSGFormThatIsNoLightGlowsByItsSurfacesArea)
        {
            // what a CSG form that can't be a light's shape glows by (glowingForm; the perforated plate of 2 x 0.3 x 2
            // with 16 holes stands for one): a point light's light spread over its surface
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::CSGLayer);
            const auto glowing = glowingForm(model);
            Assert::IsTrue(glowing.has_value() && glowing->form, L"its form", LINE_INFO());
            // less than the plate's faces and the holes' walls at their widest, more than its sides alone
            Assert::IsTrue(glowing->area > static_cast<Float>(2.4), L"more than the sides", LINE_INFO());
            Assert::IsTrue(glowing->area < static_cast<Float>(20), L"less than plate and walls", LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * model.brightness * static_cast<Float>(4) / glowing->area,
                rgbLuminance(areaEmitterRadiance(model, glowing->area)), static_cast<Float>(1e-4), L"its radiance",
                LINE_INFO()
            );
            // as a light it shines less at itself than its surface is: brighter per area
            Assert::IsTrue(
                rgbLuminance(emitterRadiance(model)) > rgbLuminance(areaEmitterRadiance(model, glowing->area)),
                L"the light's own area", LINE_INFO()
            );

            // twice the size: four times the area, the same light
            auto larger = model;
            larger.scale = model.scale * Two<Float>();
            const auto largerGlowing = glowingForm(larger);
            Assert::IsTrue(largerGlowing.has_value(), L"larger", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(4) * glowing->area, largerGlowing->area, static_cast<Float>(1e-3) * glowing->area,
                L"its area", LINE_INFO()
            );

            // none for other forms, nor for a CSG form without an end
            auto sphere = model;
            sphere.form = FormModel::of(FormKind::Sphere);
            Assert::IsFalse(glowingForm(sphere).has_value(), L"a sphere", LINE_INFO());
            auto endless = model;
            endless.form = FormModel::of(FormKind::CSG);
            endless.form.operation = raytracer::CSGOperation::Union;
            endless.form.operands[1].form = FormModel::of(FormKind::Plane);
            Assert::IsFalse(glowingForm(endless).has_value(), L"without an end", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), rgbLuminance(emitterRadiance(endless)), L"no glow", LINE_INFO());
        }

        TEST_METHOD(meshLightsFitTheirSizeAndFineOnesLightByATree)
        {
            // a prism of height 2 between two regular polygons of radius 1
            const auto prism = [](const ASizeT corners)
            {
                std::vector<Float2> outline;
                for (auto corner = Zero<ASizeT>(); corner < corners; ++corner)
                {
                    const auto angle =
                        Two<Float>() * Pi<Float>() * static_cast<Float>(corner) / static_cast<Float>(corners);
                    outline.emplace_back(std::cos(angle), std::sin(angle));
                }
                return raytracer::Mesh::buildLoftMesh(
                    outline, outline,
                    std::make_unique<raytracer::WideKDTreeTraverser<raytracer::FacetIntersection>>(),
                    std::make_unique<raytracer::BruteForceSAHKDTreeBalancer>()
                );
            };
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::Mesh);
            model.form.mesh = "prism";
            model.form.fit = One<Float>();
            Assert::IsFalse(compileLight(model).isForm(), L"no mesh, no light", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), rgbLuminance(emitterRadiance(model)), L"and no glow", LINE_INFO());

            const auto coarse = prism(4);
            const auto info = compileLight(model, coarse.get());
            Assert::IsTrue(info.isForm() && info.form->form.get() == coarse.get(), L"the mesh itself", LINE_INFO());
            // fitted to 1: a square of half diagonal 0.5 and the height 1
            const auto area = static_cast<Float>(2.0 * 0.5) + static_cast<Float>(4) * std::sqrt(Half<Float>());
            Assert::AreEqual(area, info.form->emittingArea, static_cast<Float>(1e-4), L"its area", LINE_INFO());

            const auto fine = prism(192);
            Assert::IsTrue(fine->getFaceCount() > raytracer::FacetEmitter::MaxFacets, L"many faces", LINE_INFO());
            const auto lit = compileLight(model, fine.get());
            Assert::IsTrue(lit.isForm(), L"a light too", LINE_INFO());
            Assert::IsTrue(
                std::holds_alternative<raytracer::FacetTreeEmitter>(lit.form->emitter), L"by a tree", LINE_INFO()
            );
            Assert::IsTrue(rgbLuminance(lit.emittance.rgb()) > Zero<Float>(), L"shadow rays", LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() * static_cast<Float>(4) / (OneHalf<Float>() * Pi<Float>()),
                rgbLuminance(emitterRadiance(model, fine.get())), static_cast<Float>(1e-2), L"its light over its area",
                LINE_INFO()
            );
        }

        TEST_METHOD(photometricLightsAimTheirProfileAtTheTarget)
        {
            auto model = light(LightType::Photometric);
            model.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            model.target = Float3(Zero<Float>(), Two<Float>(), static_cast<Float>(-3));
            model.profile = "downlight";
            const auto info = compileLight(model);
            Assert::IsTrue(info.isPhotometric(), L"photometric", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), length3(info.photometric->axis + OneZ<Float4>()), static_cast<Float>(1e-6),
                L"its nadir at the target", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), length3(cross3(info.photometric->tangentU, info.photometric->tangentV)
                                          - info.photometric->axis), static_cast<Float>(1e-6), L"u x v", LINE_INFO());
            Assert::IsFalse(info.photometric->profile != nullptr, L"its profile comes from the resources", LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * Two<Float>(), emittedLuminance(model), static_cast<Float>(1e-5), L"as a point light",
                LINE_INFO()
            );
        }

        TEST_METHOD(photometricOpeningsAreShapesAcrossTheAxis)
        {
            const auto panel = profileOf("0.3 1.2 0", Downwards);
            const auto pendant = profileOf("-0.4 -0.4 0", Around);
            const auto point = profileOf("0 0 0", Downwards);
            auto model = light(LightType::Photometric);
            model.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            model.target = Float3(Zero<Float>(), Two<Float>(), static_cast<Float>(-3));
            model.roll = static_cast<Float>(20);
            const auto tolerance = static_cast<Float>(1e-6);
            Assert::IsFalse(compileOpening(model, panel.get()).has_value(), L"a point by default", LINE_INFO());

            // a size of the model's: its halves along u and v, in the light's frame
            model.opening.kind = PhotometricOpeningKind::Rectangle;
            model.opening.size = Float2(static_cast<Float>(0.6), static_cast<Float>(0.3));
            const auto frame = *compileLight(model).photometric;
            const auto rectangle = compileOpening(model, panel.get());
            Assert::IsTrue(rectangle.has_value(), L"a rectangle", LINE_INFO());
            Assert::IsTrue(rectangle->kind == raytracer::ShapeLightKind::Rectangle, L"its kind", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), rectangle->radius, tolerance, L"half along u", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), rectangle->halfLength, tolerance, L"half along v", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), length3(rectangle->axis - frame.axis), tolerance, L"its axis", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), length3(rectangle->axis + OneZ<Float4>()), tolerance, L"at the target",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), length3(rectangle->tangentU - frame.tangentU), tolerance, L"its side u",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), length3(rectangle->tangentV - frame.tangentV), tolerance, L"its side v",
                             LINE_INFO());
            Assert::IsFalse(rectangle->twoSided, L"no light behind it", LINE_INFO());
            Assert::IsTrue(compileOpening(model, pendant.get())->twoSided, L"light behind it", LINE_INFO());
            Assert::IsTrue(compileOpening(model, nullptr).has_value(), L"also without a profile", LINE_INFO());
            model.opening.kind = PhotometricOpeningKind::Ellipse;
            Assert::IsTrue(compileOpening(model, panel.get())->kind == raytracer::ShapeLightKind::Ellipse,
                           L"an ellipse", LINE_INFO());

            // the file's: its length along u, its width along v, times the scene's units per metre
            model.opening.kind = PhotometricOpeningKind::Profile;
            const auto filed = compileOpening(model, panel.get());
            Assert::IsTrue(filed.has_value() && filed->kind == raytracer::ShapeLightKind::Rectangle,
                           L"the file's rectangle", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), filed->radius, tolerance, L"half its length", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), filed->halfLength, tolerance, L"half its width", LINE_INFO());
            model.opening.scale = static_cast<Float>(100);
            const auto scaled = compileOpening(model, pendant.get());
            Assert::IsTrue(scaled.has_value() && scaled->kind == raytracer::ShapeLightKind::Ellipse,
                           L"the file's disc", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(20), scaled->radius, static_cast<Float>(1e-4), L"in centimetres",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(20), scaled->halfLength, static_cast<Float>(1e-4), L"both ways",
                             LINE_INFO());
            Assert::IsTrue(scaled->twoSided, L"glowing from both sides", LINE_INFO());
            Assert::IsFalse(compileOpening(model, point.get()).has_value(), L"a file without an opening", LINE_INFO());
            Assert::IsFalse(compileOpening(model, nullptr).has_value(), L"no file", LINE_INFO());

            auto other = light(LightType::Point);
            other.opening.kind = PhotometricOpeningKind::Rectangle;
            Assert::IsFalse(compileOpening(other, panel.get()).has_value(), L"another type of light", LINE_INFO());
        }

        TEST_METHOD(photometricOpeningsWithAHeightAreSolids)
        {
            using raytracer::PhotometricSolidKind;
            auto model = light(LightType::Photometric);
            model.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            model.target = Float3(Zero<Float>(), Zero<Float>(), Zero<Float>());
            const auto point = profileOf("0 0 0", Downwards);
            const auto tolerance = static_cast<Float>(1e-5);

            // the model's: a rectangle's box, an ellipse's cylinder, an ellipsoid; flat without a height
            model.opening.kind = PhotometricOpeningKind::Rectangle;
            model.opening.size = Float2(static_cast<Float>(0.6), static_cast<Float>(0.3));
            Assert::IsFalse(compileOpeningSolid(model, point.get()).has_value(), L"flat", LINE_INFO());
            Assert::IsTrue(compileOpening(model, point.get()).has_value(), L"a shape", LINE_INFO());
            model.opening.height = static_cast<Float>(0.2);
            const auto box = compileOpeningSolid(model, point.get());
            Assert::IsTrue(box && box->kind == PhotometricSolidKind::Box, L"a box", LINE_INFO());
            Assert::IsFalse(compileOpening(model, point.get()).has_value(), L"no flat shape", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), x(box->halfSizes), tolerance, L"half along u", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), y(box->halfSizes), tolerance, L"half its height", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), z(box->halfSizes), tolerance, L"half along v", LINE_INFO());
            model.opening.kind = PhotometricOpeningKind::Ellipse;
            Assert::IsTrue(compileOpeningSolid(model, point.get())->kind == PhotometricSolidKind::Cylinder,
                           L"a cylinder", LINE_INFO());
            model.opening.kind = PhotometricOpeningKind::Ellipsoid;
            Assert::IsTrue(compileOpeningSolid(model, point.get())->kind == PhotometricSolidKind::Ellipsoid,
                           L"an ellipsoid", LINE_INFO());

            // its light: the solid as a convex form around the position, the radiance the intensity per the area
            // along the axis (aimed down: 0.6 x 0.3 of the box)
            model.opening.kind = PhotometricOpeningKind::Rectangle;
            const auto info = compileLight(model, nullptr, nullptr, point);
            Assert::IsTrue(info.isPhotometric() && info.isForm() && !info.isShape(), L"a form", LINE_INFO());
            Assert::IsTrue(info.form->convex() != nullptr, L"convex", LINE_INFO());
            Assert::IsTrue(info.photometric->solid.has_value(), L"its solid", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.18), info.photometric->solid->referenceArea, tolerance,
                             L"the area along the axis", LINE_INFO());
            Assert::AreEqual(Pi<Float>() * Two<Float>() / static_cast<Float>(0.18),
                             rgbLuminance(info.emittance.rgb()), static_cast<Float>(1e-3), L"its radiance",
                             LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() / static_cast<Float>(0.18),
                rgbLuminance(raytracer::RGBS(openingSolidRadiance(model, info.photometric->solid->referenceArea)).rgb()),
                static_cast<Float>(1e-3), L"its glowing object's", LINE_INFO()
            );
            // the form reaches the box's half sizes: 0.1 along the axis (y), 0.3 along u (-x for a light aimed down)
            const auto top = info.form->distance(Float4(Zero<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()),
                                                 -OneY<Float4>());
            Assert::AreEqual(static_cast<Float>(0.9), top, static_cast<Float>(1e-3), L"its top", LINE_INFO());
            const auto side = info.form->distance(OneX<Float4>(), -OneX<Float4>());
            Assert::AreEqual(static_cast<Float>(0.7), side, static_cast<Float>(1e-3), L"its side along u",
                             LINE_INFO());
            const auto front = info.form->distance(OneZ<Float4>(), -OneZ<Float4>());
            Assert::AreEqual(static_cast<Float>(0.85), front, static_cast<Float>(1e-3), L"its side along v",
                             LINE_INFO());

            // a file's: a lying cylinder 1.2 long and 0.1 across at 2 units per metre, its length along u
            model.opening = {};
            model.opening.kind = PhotometricOpeningKind::Profile;
            model.opening.scale = Two<Float>();
            const auto tube = profileOf("-0.1 1.2 -0.1", Downwards);
            const auto lying = compileOpeningSolid(model, tube.get());
            Assert::IsTrue(lying && lying->kind == PhotometricSolidKind::CylinderAlongLength, L"lying", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.2), x(lying->halfSizes), tolerance, L"half its length", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), y(lying->halfSizes), tolerance, L"its radius", LINE_INFO());
            const auto tubeInfo = compileLight(model, nullptr, nullptr, tube);
            Assert::IsTrue(tubeInfo.isForm(), L"a form", LINE_INFO());
            // its length along u (-x for a light aimed down): 1.2 to either side, 0.1 along the axis
            Assert::AreEqual(static_cast<Float>(0.8), tubeInfo.form->distance(OneX<Float4>() * Float4(Two<Float>()),
                                                                             -OneX<Float4>()),
                             static_cast<Float>(1e-3), L"its end", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9), tubeInfo.form->distance(OneY<Float4>(), -OneY<Float4>()),
                             static_cast<Float>(1e-3), L"its side", LINE_INFO());
            Assert::IsFalse(compileOpeningSolid(model, point.get()).has_value(), L"none without the file's",
                            LINE_INFO());
        }

        TEST_METHOD(aPhotometricOpeningsRadianceIsItsPeakIntensityOverItsArea)
        {
            const auto panel = profileOf("0.3 1.2 0", Downwards);
            const auto pendant = profileOf("-0.4 -0.4 0", Around);
            auto model = light(LightType::Photometric);
            model.target = Float3(One<Float>(), Zero<Float>(), static_cast<Float>(3));
            // as a point: the intensity pi times the brightness, its profile from the resources
            const auto asPoint = compileLight(model, nullptr, nullptr, panel);
            Assert::IsTrue(asPoint.isPhotometric() && !asPoint.isShape(), L"a point", LINE_INFO());
            Assert::IsTrue(asPoint.photometric->profile == panel, L"its profile", LINE_INFO());
            Assert::AreEqual(Pi<Float>() * Two<Float>(), rgbLuminance(asPoint.emittance.rgb()),
                             static_cast<Float>(1e-4), L"its intensity", LINE_INFO());

            // with the file's opening: that intensity over its area
            model.opening.kind = PhotometricOpeningKind::Profile;
            const auto sized = compileLight(model, nullptr, nullptr, panel);
            Assert::IsTrue(sized.isPhotometric() && sized.isShape(), L"photometric, with a shape", LINE_INFO());
            const auto radiance = Pi<Float>() * Two<Float>() / static_cast<Float>(0.36);
            Assert::AreEqual(radiance, rgbLuminance(sized.emittance.rgb()), static_cast<Float>(1e-3),
                             L"over its area", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), length3(openingEmitterRadiance(model, *sized.shape) - sized.emittance.rgb()),
                static_cast<Float>(1e-4), L"what its glowing object shows", LINE_INFO()
            );
            // a gel dims both alike
            auto gelled = model;
            gelled.gel = Color::linearSRGB(One<Float>(), Half<Float>(), Zero<Float>());
            const auto gelledInfo = compileLight(gelled, nullptr, nullptr, panel);
            Assert::AreEqual(
                Zero<Float>(),
                length3(openingEmitterRadiance(gelled, *gelledInfo.shape)
                        - gelledInfo.emittance.rgb() * gelledInfo.gel),
                static_cast<Float>(1e-4), L"through its gel", LINE_INFO()
            );
            // one that glows from both sides: over one side's area
            const auto both = compileLight(model, nullptr, nullptr, pendant);
            Assert::IsTrue(both.shape->twoSided, L"both sides", LINE_INFO());
            Assert::AreEqual(
                Pi<Float>() * Two<Float>() / (Pi<Float>() * static_cast<Float>(0.04)),
                rgbLuminance(both.emittance.rgb()), static_cast<Float>(1e-2), L"one side's area", LINE_INFO()
            );
            // without its file: the point, which lights nothing
            const auto missing = compileLight(model);
            Assert::IsFalse(missing.isShape(), L"no opening without the file", LINE_INFO());
        }

        TEST_METHOD(frameRotationTurnsTheModelAxesIntoAnOpeningsFrame)
        {
            for (const auto& target :
                 {Float3(Zero<Float>(), NegativeOne<Float>(), Zero<Float>()),
                  Float3(One<Float>(), NegativeOne<Float>(), Half<Float>()),
                  Float3(Zero<Float>(), static_cast<Float>(3), Zero<Float>())})
            {
                auto model = light(LightType::Photometric);
                model.position = Zero<Float3>();
                model.target = target;
                model.roll = static_cast<Float>(30);
                model.opening.kind = PhotometricOpeningKind::Rectangle;
                const auto opening = *compileOpening(model, nullptr);
                const auto rotation = frameRotation(opening.axis, opening.tangentU);
                const auto matrix = rotate(
                    rotate(rotate(Identity<MFloat4x4>(), z(rotation), OneZ<Float4>()), y(rotation), OneY<Float4>()),
                    x(rotation), OneX<Float4>()
                );
                Assert::AreEqual(
                    Zero<Float>(), length3(matrix * OneX<Float4>() - opening.tangentU), static_cast<Float>(1e-5),
                    L"x along u", LINE_INFO()
                );
                Assert::AreEqual(
                    Zero<Float>(), length3(matrix * OneY<Float4>() - opening.axis), static_cast<Float>(1e-5),
                    L"y along the axis", LINE_INFO()
                );
            }
        }

        TEST_METHOD(aTubePathIsOneLight)
        {
            // a neon stroke: its surface's facets light, its area that of the capsules' union
            auto model = light(LightType::Form);
            model.form = FormModel::of(FormKind::TubePath);
            const auto info = compileLight(model);
            Assert::IsTrue(info.form.has_value(), L"it lights", LINE_INFO());
            // three segments of the lengths 1.7, 2.081 and 1.7 around a radius of 0.15, and a sphere's caps; less
            // where the tubes meet at the bends
            const auto lengths = 1.7 + std::hypot(1.2, 1.7) + 1.7;
            const auto whole = 2.0 * 3.14159265 * 0.15 * lengths + 4.0 * 3.14159265 * 0.15 * 0.15;
            const auto area = static_cast<double>(info.form->emittingArea);
            Assert::IsTrue(area < whole && area > 0.85 * whole, L"about the tubes' area", LINE_INFO());
        }

        TEST_METHOD(aLightsSurfaceIsItsImagesAndItsHoneycomb)
        {
            // an image of the values 0.5 and 1.5, another of 4
            raytracer::HDRImage halves(Size2(2, 1));
            halves[0] = zeroW(Float4(Half<Float>()));
            halves[1] = zeroW(Float4(static_cast<Float>(1.5)));
            raytracer::HDRImage bright(Size2(1, 1));
            bright[0] = zeroW(Float4(static_cast<Float>(4)));
            auto asked = std::vector<std::string>{};
            const auto images = [&](const std::string& name) -> const raytracer::HDRImage*
            {
                asked.push_back(name);
                return name == "halves" ? &halves : name == "bright" ? &bright : nullptr;
            };

            auto box = light(LightType::Box);
            Assert::IsTrue(compileLightSurface(box, images) == nullptr, L"neither", LINE_INFO());
            box.texture.faces[3] = "halves";
            box.texture.faces[0] = "bright";
            box.texture.faces[5] = "missing";
            box.emittingFaces = LightModel::faceBit(1, true) | LightModel::faceBit(0, false)
                | LightModel::faceBit(2, true);
            auto surface = compileLightSurface(box, images);
            Assert::IsTrue(surface != nullptr, L"images", LINE_INFO());
            Assert::IsTrue(surface->getImage(3) == &halves && surface->getImage(0) == &bright, L"by face", LINE_INFO());
            Assert::IsTrue(surface->getImage(5) == nullptr, L"an image that isn't there", LINE_INFO());
            Assert::AreEqual(One<Float>(), surface->getScale(3), static_cast<Float>(1e-6), L"a mean of 1", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.25), surface->getScale(0), static_cast<Float>(1e-6), L"per its mean", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), surface->honeycombSlope, L"no honeycomb", LINE_INFO());
            // a face that doesn't glow has no image
            box.emittingFaces = LightModel::faceBit(1, true);
            asked.clear();
            surface = compileLightSurface(box, images);
            Assert::IsTrue(surface->getImage(0) == nullptr, L"only the glowing face's", LINE_INFO());
            Assert::IsTrue(asked == std::vector<std::string>{"halves"}, L"nor is it loaded", LINE_INFO());
            // a filter: the image as it is, up to 1
            box.texture.mode = LightTextureMode::Filter;
            surface = compileLightSurface(box, images);
            Assert::AreEqual(One<Float>(), surface->getScale(3), L"as it is", LINE_INFO());
            Assert::AreEqual(One<Float>(), surface->most, L"at most 1", LINE_INFO());
            Assert::AreEqual(One<Float>(), surface->radianceBound(), static_cast<Float>(1e-6), L"its bound", LINE_INFO());

            auto disc = light(LightType::Disc);
            disc.honeycomb = static_cast<Float>(30);
            surface = compileLightSurface(disc, images);
            Assert::IsTrue(surface != nullptr && surface->getImage(0) == nullptr, L"a honeycomb alone", LINE_INFO());
            Assert::AreEqual(
                std::sqrt(static_cast<Float>(3)), surface->honeycombSlope, static_cast<Float>(1e-5), L"1 / tan 30",
                LINE_INFO()
            );
            disc.texture.image = "bright";
            Assert::IsTrue(compileLightSurface(disc, images)->getImage(0) == &bright, L"a disc's image", LINE_INFO());

            auto tube = light(LightType::Tube);
            Assert::IsTrue(compileLightSurface(tube, images) == nullptr, L"neither", LINE_INFO());
            tube.honeycomb = static_cast<Float>(30);
            surface = compileLightSurface(tube, images);
            Assert::IsTrue(surface != nullptr && surface->getImage(0) == nullptr, L"a tube's honeycomb", LINE_INFO());
            tube.texture.image = "halves";
            tube.texture.rotation = static_cast<Float>(90);
            surface = compileLightSurface(tube, images);
            Assert::IsTrue(surface != nullptr && surface->getImage(0) == &halves, L"a tube's image", LINE_INFO());
            Assert::AreEqual(
                std::sqrt(static_cast<Float>(3)), surface->honeycombSlope, static_cast<Float>(1e-5), L"1 / tan 30",
                LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>() * Pi<Float>(), surface->getRotation(), static_cast<Float>(1e-6), L"its image turned",
                LINE_INFO()
            );

            // a form light's image on its form; no honeycomb
            auto form = light(LightType::Form);
            form.honeycomb = static_cast<Float>(30);
            Assert::IsTrue(compileLightSurface(form, images) == nullptr, L"a form has no honeycomb", LINE_INFO());
            form.texture.image = "bright";
            surface = compileLightSurface(form, images);
            Assert::IsTrue(surface != nullptr && surface->getImage(0) == &bright, L"a form's image", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), surface->honeycombSlope, L"still none", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.25), surface->getScale(0), static_cast<Float>(1e-6), L"per its mean", LINE_INFO()
            );

            auto point = light(LightType::Point);
            point.texture.image = "halves";
            point.honeycomb = static_cast<Float>(30);
            Assert::IsTrue(compileLightSurface(point, images) == nullptr, L"other lights have none", LINE_INFO());
        }

        TEST_METHOD(aLightsSurfaceHasItsFalloff)
        {
            const auto none = [](const std::string&) -> const raytracer::HDRImage* { return nullptr; };
            for (const auto type : {LightType::Box, LightType::Disc, LightType::Tube, LightType::Form})
            {
                auto falling = light(type);
                Assert::IsTrue(compileLightSurface(falling, none) == nullptr, L"an even glow", LINE_INFO());
                falling.falloff = Two<Float>();
                const auto surface = compileLightSurface(falling, none);
                Assert::IsTrue(surface != nullptr, L"a falloff alone", LINE_INFO());
                Assert::AreEqual(Two<Float>(), surface->falloff, L"as it is", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), surface->honeycombSlope, L"no honeycomb", LINE_INFO());
                falling.falloff = NegativeOne<Float>();
                Assert::IsTrue(compileLightSurface(falling, none) == nullptr, L"none below 0", LINE_INFO());
            }
            for (const auto type : {LightType::Point, LightType::Sphere, LightType::Spot, LightType::Photometric,
                                    LightType::Directional})
            {
                auto other = light(type);
                other.falloff = Two<Float>();
                Assert::IsTrue(compileLightSurface(other, none) == nullptr, L"other lights have none", LINE_INFO());
            }
        }

        TEST_METHOD(honeycombSlopeIsTheCotangentOfItsCutoff)
        {
            auto model = light(LightType::Spot);
            Assert::AreEqual(Zero<Float>(), compileSpot(model).honeycombSlope, L"passthrough", LINE_INFO());
            model.spot.filter = SpotFilter::Honeycomb;
            model.spot.cutoffAngle = static_cast<Float>(30);
            Assert::AreEqual(
                std::sqrt(static_cast<Float>(3)), compileSpot(model).honeycombSlope, static_cast<Float>(1e-5),
                L"1 / tan 30", LINE_INFO()
            );
            model.spot.cutoffAngle = static_cast<Float>(90);
            Assert::IsTrue(
                compileSpot(model).honeycombSlope > Zero<Float>(), L"a cut-off below 90 degrees", LINE_INFO()
            );
        }

        TEST_METHOD(spotAxisBrightnessIsWhatTheShutterLetsThrough)
        {
            // a small emitter all seen through the shutter: its light from 1 + length away
            auto model = light(LightType::Spot);
            model.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            model.target = Zero<Float3>();
            model.spot.emitter = {SpotOutlineShape::Disc, static_cast<Float>(0.01), {}};
            model.spot.shutter = {SpotOutlineShape::Disc, static_cast<Float>(0.1), {}};
            model.spot.length = static_cast<Float>(0.2);
            const auto expected = Two<Float>() / static_cast<Float>(1.2 * 1.2);
            Assert::AreEqual(
                expected, spotAxisBrightness(model), static_cast<Float>(1e-3) * expected, L"a small emitter",
                LINE_INFO()
            );
            model.spot.emitter.radius = Zero<Float>();
            Assert::AreEqual(
                expected, spotAxisBrightness(model), static_cast<Float>(1e-5) * expected, L"a point emitter",
                LINE_INFO()
            );
            model.spot.emitter.radius = static_cast<Float>(1e-4);
            Assert::AreEqual(
                expected, spotAxisBrightness(model), static_cast<Float>(1e-3) * expected, L"a tiny emitter", LINE_INFO()
            );

            model.spot.emitter.radius = static_cast<Float>(0.01);
            model.spot.filter = SpotFilter::Honeycomb;
            model.spot.cutoffAngle = One<Float>();
            const auto filtered = spotAxisBrightness(model);
            Assert::IsTrue(
                filtered > static_cast<Float>(0.3) * expected && filtered < static_cast<Float>(0.9) * expected,
                L"a honeycomb dims it", LINE_INFO()
            );

            model.spot.filter = SpotFilter::Passthrough;
            model.spot.shutter.radius = Zero<Float>();
            Assert::AreEqual(Zero<Float>(), spotAxisBrightness(model), L"a closed shutter", LINE_INFO());
        }

        TEST_METHOD(spotRotationTurnsTheModelAxesIntoTheSpotsFrame)
        {
            // straight down, oblique, level along +x (u along -z: beta at 90 degrees) and along -z, straight up; rolled
            for (const auto& target :
                 {Float3(Zero<Float>(), NegativeOne<Float>(), Zero<Float>()),
                  Float3(One<Float>(), NegativeOne<Float>(), Half<Float>()),
                  Float3(Two<Float>(), Zero<Float>(), Zero<Float>()),
                  Float3(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>()),
                  Float3(Zero<Float>(), static_cast<Float>(3), Zero<Float>())})
            {
                for (const auto roll : raytracer::floatArray({0, 30}))
                {
                    auto model = light(LightType::Spot);
                    model.position = Zero<Float3>();
                    model.target = target;
                    model.roll = roll;
                    const auto spot = compileSpot(model);
                    const auto rotation = spotRotation(spot);
                    // as ObjectGeometry applies it: about z, then y, then x, each in degrees
                    const auto matrix = rotate(
                        rotate(rotate(Identity<MFloat4x4>(), z(rotation), OneZ<Float4>()), y(rotation), OneY<Float4>()),
                        x(rotation), OneX<Float4>()
                    );
                    Assert::AreEqual(
                        Zero<Float>(), length3(matrix * OneX<Float4>() - spot.tangentU), static_cast<Float>(1e-5),
                        L"x along u", LINE_INFO()
                    );
                    Assert::AreEqual(
                        Zero<Float>(), length3(matrix * OneY<Float4>() - spot.axis), static_cast<Float>(1e-5),
                        L"y along the axis", LINE_INFO()
                    );
                    Assert::AreEqual(
                        Zero<Float>(), length3(matrix * OneZ<Float4>() + spot.tangentV), static_cast<Float>(1e-5),
                        L"z along -v", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(spotsOpeningGlowsWithItsEmittersRadiance)
        {
            auto model = light(LightType::Spot);
            model.target = Float3(One<Float>(), Zero<Float>(), static_cast<Float>(3));
            model.spot.emitter = {SpotOutlineShape::Disc, static_cast<Float>(0.1), Float2(static_cast<Float>(0.2))};
            Assert::AreEqual(rgbLuminance(compileLight(model).emittance.rgb()), rgbLuminance(emitterRadiance(model)),
                             static_cast<Float>(1e-4), L"the emitter's radiance", LINE_INFO());
            model.spot.emitter.radius = Zero<Float>();
            Assert::AreEqual(
                Zero<Float>(), rgbLuminance(emitterRadiance(model)), L"a point emitter shows nothing", LINE_INFO()
            );
        }
    };
}
