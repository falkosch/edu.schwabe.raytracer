#include "raytracing_tests.h"

#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/caustics/CausticPhotonTree.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <shading.h>

#include <memory>

namespace raytracer::test
{
    using namespace shading;

    TEST_CLASS(CausticPhotonTreeTest)
    {
        static constexpr auto PhotonCount = ASizeT{16384};
        static constexpr auto Neighbours = static_cast<Float>(64);
        static constexpr auto MostGrowth = static_cast<Float>(4);

        // Two lights of the emittances 1 and 2
        [[nodiscard]] static std::unique_ptr<Scene> scene()
        {
            auto scene = std::make_unique<Scene>();
            for (const auto brightness : {One<Float>(), Two<Float>()})
            {
                auto light = std::make_unique<LightInfo>();
                light->emittance = brightness * One<RGBS>();
                scene->getLights().push_back(std::move(light));
            }
            return scene;
        }

        [[nodiscard]] static SpectralContext contextAt(const Scene& scene, const Float share)
        {
            return scene.createSpectralContext(spectral::LAMBDA_MIN + share * spectral::DELTA_LAMBDA);
        }

        // A photon's flux per wavelength: rising with it
        [[nodiscard]] static spectral::SpectralVector fluxAt(const Float heroLambda)
        {
            const auto lanes = spectral::SpectralVector(0, 1, 2, 3, 4, 5, 6, 7);
            const auto wavelengths =
                spectral::SpectralVector(heroLambda) + lanes * spectral::SpectralVector(spectral::DELTA_LAMBDA);
            return wavelengths / spectral::SpectralVector(spectral::LAMBDA_MIN);
        }

        // Photons of the light spread evenly over the square from -1 to 1 in y = 0, straight from above: the light per
        // area is fluxAt, where each wavelength of the visible range is among theirs
        [[nodiscard]] static CausticPhotonTree::Photons evenPhotons(const UInt_32 light = Zero<UInt_32>())
        {
            auto photons = CausticPhotonTree::Photons(PhotonCount);
            for (auto i = Zero<ASizeT>(); i < PhotonCount; ++i)
            {
                const auto place = sequencePoint2D(light, i);
                auto& photon = photons[i];
                photon.position = Float4(
                    Two<Float>() * x(place) - One<Float>(), Zero<Float>(), Two<Float>() * y(place) - One<Float>(),
                    One<Float>()
                );
                photon.normal = OneY<Float4>();
                photon.direction = -OneY<Float4>();
                const auto stratum = (static_cast<Float>(i % 8) + Half<Float>()) / static_cast<Float>(8);
                photon.heroLambda = spectral::LAMBDA_MIN + stratum * spectral::DELTA_LAMBDA;
                photon.flux.data = fluxAt(photon.heroLambda)
                    * spectral::SpectralVector(static_cast<Float>(4) / static_cast<Float>(PhotonCount));
                photon.light = light;
                photon.wavelengths = static_cast<UInt_32>(spectral::SPECTRAL_SAMPLES);
            }
            return photons;
        }

        // Something at every point of the square, whatever the direction down, and nothing elsewhere
        [[nodiscard]] static bool squareBelow(const Float4& from, const Float4& direction, const Float reach)
        {
            const auto outside = abs(from) > One<Float4>();
            const auto reaches = y(from) >= Zero<Float>() && y(from) + y(direction) * reach <= Zero<Float>();
            return reaches && !x(outside) && !z(outside);
        }

        [[nodiscard]] static CausticPhotonTree
        treeOf(const CausticPhotonTree::Photons& photons, const ASizeT step = One<ASizeT>())
        {
            const auto eye = Float4(Zero<Float>(), static_cast<Float>(5), Zero<Float>(), One<Float>());
            return CausticPhotonTree(
                photons, step, Neighbours / static_cast<Float>(step), MostGrowth, eye, static_cast<Float>(1e-5),
                squareBelow
            );
        }

        [[nodiscard]] static Float4 at(const double x, const double z)
        {
            return Float4(static_cast<Float>(x), Zero<Float>(), static_cast<Float>(z), One<Float>());
        }

        // The mean light on 32 x 32 points of the square from -extent to extent
        [[nodiscard]] static spectral::SpectralVector
        meanLight(const CausticPhotonTree& tree, const SpectralContext& context, const double extent = 0.6)
        {
            constexpr auto Side = 32;
            auto sum = Zero<spectral::SpectralVector>();
            for (auto row = 0; row < Side; ++row)
            {
                for (auto column = 0; column < Side; ++column)
                {
                    const auto x = extent * (2.0 * (column + 0.5) / Side - 1.0);
                    const auto z = extent * (2.0 * (row + 0.5) / Side - 1.0);
                    sum += tree.lightAt(context, at(x, z), OneY<Float4>()).irradiance.data;
                }
            }
            return sum * spectral::SpectralVector(static_cast<Float>(1.0 / (Side * Side)));
        }

        // (a point's light at the ends of the visible range, where photons lie to one side of it only, is up to half a
        // wavelength step's off)
        static void assertSpectrum(
            const spectral::SpectralVector& expected, const spectral::SpectralVector& actual, const double tolerance,
            const wchar_t* const what, const __LineInfo* const line
        )
        {
            constexpr auto AtTheEnds = 0.07;
            for (auto lane = Zero<ASizeT>(); lane < spectral::SPECTRAL_SAMPLES; ++lane)
            {
                const auto end = lane == Zero<ASizeT>() || lane == spectral::SPECTRAL_SAMPLES - One<ASizeT>();
                Assert::AreEqual(
                    static_cast<double>(expected[lane]), static_cast<double>(actual[lane]),
                    (tolerance + (end ? AtTheEnds : 0.0)) * static_cast<double>(expected[lane]), what, line
                );
            }
        }

    public:
        TEST_METHOD(noPhotonsBringNoLight)
        {
            const auto lights = scene();
            const auto light = CausticPhotonTree().lightAt(contextAt(*lights, Half<Float>()), at(0, 0), OneY<Float4>());
            Assert::AreEqual(Zero<Float>(), light.cosine, L"none", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), horizontalSum(light.irradiance.data), L"none", LINE_INFO());
        }

        TEST_METHOD(evenPhotonsGiveTheirLightPerArea)
        {
            // at each wavelength, whichever the point's context has; around the middle and all over the surface, though
            // the discs of the photons at its edges reach beyond it; by all photons and by one of every eight
            const auto lights = scene();
            const auto photons = evenPhotons();
            for (const auto step : {ASizeT{1}, ASizeT{8}})
            {
                const auto tree = treeOf(photons, step);
                for (const auto share : {static_cast<Float>(0.1), static_cast<Float>(0.6)})
                {
                    const auto context = contextAt(*lights, share);
                    const auto expected = fluxAt(context.heroLambda) * context.lightEmittance[0].data;
                    assertSpectrum(expected, meanLight(tree, context), 0.02, L"around the middle", LINE_INFO());
                    assertSpectrum(expected, meanLight(tree, context, 1.0), 0.02, L"all over it", LINE_INFO());
                    const auto middle = tree.lightAt(context, at(0.1, -0.2), OneY<Float4>());
                    Assert::AreEqual(One<Float>(), middle.cosine, static_cast<Float>(1e-4), L"its cosine", LINE_INFO());
                    if (step == One<ASizeT>())
                    {
                        // (eight neighbours of every eighth photon tell a point's light within a third)
                        assertSpectrum(expected, middle.irradiance.data, 0.1, L"in the middle", LINE_INFO());
                    }
                    const auto beyond = tree.lightAt(context, at(1.5, 0.0), OneY<Float4>());
                    Assert::AreEqual(Zero<Float>(), beyond.cosine, L"beyond", LINE_INFO());
                }
            }
        }

        TEST_METHOD(eachLightKeepsItsEmittance)
        {
            const auto lights = scene();
            auto photons = evenPhotons(0);
            const auto second = evenPhotons(1);
            photons.insert(photons.end(), second.begin(), second.end());
            const auto context = contextAt(*lights, Half<Float>());
            const auto expected =
                fluxAt(context.heroLambda) * (context.lightEmittance[0].data + context.lightEmittance[1].data);
            assertSpectrum(expected, meanLight(treeOf(photons), context), 0.02, L"both lights'", LINE_INFO());
        }

        TEST_METHOD(photonsOfManyLightsKeepTheirEmittances)
        {
            // four lights in turn, two pairs of which share a place in a lookup's sums
            const auto lights = scene();
            for (const auto brightness : {static_cast<Float>(3), Half<Float>()})
            {
                auto light = std::make_unique<LightInfo>();
                light->emittance = brightness * One<RGBS>();
                lights->getLights().push_back(std::move(light));
            }
            auto photons = CausticPhotonTree::Photons();
            for (const auto light : {0u, 2u, 1u, 3u})
            {
                const auto of = evenPhotons(light);
                photons.insert(photons.end(), of.begin(), of.end());
            }
            const auto context = contextAt(*lights, Half<Float>());
            auto emittance = Zero<spectral::SpectralVector>();
            for (const auto& each : context.lightEmittance)
            {
                emittance = emittance + each.data;
            }
            assertSpectrum(
                fluxAt(context.heroLambda) * emittance, meanLight(treeOf(photons), context), 0.02, L"all four lights'",
                LINE_INFO()
            );
        }

        TEST_METHOD(theOtherSideAndWhatLiesAboveStayDark)
        {
            const auto lights = scene();
            const auto tree = treeOf(evenPhotons());
            const auto context = contextAt(*lights, Half<Float>());
            Assert::AreEqual(
                Zero<Float>(), tree.lightAt(context, at(0, 0), -OneY<Float4>()).cosine, L"from below", LINE_INFO()
            );
            const auto above = Float4(Zero<Float>(), Half<Float>(), Zero<Float>(), One<Float>());
            Assert::AreEqual(
                Zero<Float>(), tree.lightAt(context, above, OneY<Float4>()).cosine, L"above", LINE_INFO()
            );
        }

        TEST_METHOD(aDispersedPhotonsLightStaysAtItsWavelengths)
        {
            // photons of the wavelengths of one lane alone: no light in the others
            const auto lights = scene();
            auto photons = evenPhotons();
            constexpr auto Lane = ASizeT{3};
            for (auto& photon : photons)
            {
                auto alone = Zero<spectral::SpectralVector>();
                alone[Lane] = photon.flux.data[Lane];
                photon.flux.data = alone;
                photon.wavelengths = One<UInt_32>();
                photon.dispersed = true;
            }
            const auto tree = treeOf(photons);
            // (tents of an eighth of a step, as many contexts as the photons have)
            const auto context = lights->createSpectralContext(
                spectral::LAMBDA_MIN + Half<Float>() * spectral::DELTA_LAMBDA,
                spectral::DELTA_LAMBDA * static_cast<Float>(0.25)
            );
            const auto light = meanLight(tree, context);
            const auto expected = fluxAt(context.heroLambda) * context.lightEmittance[0].data;
            for (auto lane = Zero<ASizeT>(); lane < spectral::SPECTRAL_SAMPLES; ++lane)
            {
                Assert::AreEqual(
                    lane == Lane ? expected[lane] : Zero<Float>(), light[lane],
                    lane == Lane ? static_cast<Float>(0.04) * expected[lane] : Zero<Float>(), L"a lane", LINE_INFO()
                );
            }
        }
    };
}
