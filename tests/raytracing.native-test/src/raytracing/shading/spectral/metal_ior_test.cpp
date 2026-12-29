#include "raytracing_tests.h"
#include "raytracing/shading/brdf/SpecularFresnel.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/metal_ior.h"

#include <vectorization.h>

#include <array>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    namespace
    {
        constexpr std::array Metals{Metal::Cu, Metal::Au, Metal::Al, Metal::Fe, Metal::Ag};

        // The table's values from the first one on as one block of 8 wavelengths
        [[nodiscard]] SpectralVector block(const std::vector<Float>& values, const ASizeT first)
        {
            return SpectralVector(
                values[first], values[first + 1], values[first + 2], values[first + 3], values[first + 4],
                values[first + 5], values[first + 6], values[first + 7]
            );
        }

        // The xyY of a reflectance table under D65, summed over its 5 nm steps
        [[nodiscard]] Float4 chromaticity(const std::vector<Float>& reflectance)
        {
            auto X = Zero<Float>();
            auto Y = Zero<Float>();
            auto Z = Zero<Float>();
            auto white = Zero<Float>();
            for (auto i = Zero<ASizeT>(); i < MetalTableSize; ++i)
            {
                const auto wavelength = Float8(MetalTableFirst + static_cast<Float>(i) * MetalTableStep);
                const auto cmf = cmfAt(wavelength);
                const auto light = x1(illuminantAt(Illuminant::D65, wavelength));
                X += reflectance[i] * light * x1(cmf.xBar);
                Y += reflectance[i] * light * x1(cmf.yBar);
                Z += reflectance[i] * light * x1(cmf.zBar);
                white += light * x1(cmf.yBar);
            }
            return Float4(X / (X + Y + Z), Y / (X + Y + Z), Y / white, Zero<Float>());
        }
    }

    TEST_CLASS (MetalIORTest)
    {
        public
        :
        TEST_METHOD(givesTheMeasurementsBetweenItsSteps)
        {
            // measured values of each metal (nm, n, k), which lie between the tables' 5 nm steps
            struct Measured
            {
                Metal metal;
                Float wavelength;
                Float n;
                Float k;
            };
            const Measured measurements[] = {
                {Metal::Cu, static_cast<Float>(616.8), static_cast<Float>(0.3), static_cast<Float>(3.205)},
                {Metal::Au, static_cast<Float>(520.9), static_cast<Float>(0.62), static_cast<Float>(2.081)},
                {Metal::Al, static_cast<Float>(442.8), static_cast<Float>(0.6079), static_cast<Float>(5.3676)},
                {Metal::Fe, static_cast<Float>(617), static_cast<Float>(2.88), static_cast<Float>(3.05)},
                {Metal::Ag, static_cast<Float>(413.3), static_cast<Float>(0.05), static_cast<Float>(2.275)},
            };
            for (const auto& [metal, wavelength, n, k] : measurements)
            {
                const auto ior = metalIOR(metal, Float8(wavelength));
                Assert::AreEqual(n, x1(ior.n), static_cast<Float>(0.012), L"n", LINE_INFO());
                Assert::AreEqual(k, x1(ior.k), static_cast<Float>(0.012), L"k", LINE_INFO());
                Assert::AreEqual(x1(ior.n), x8(ior.n), L"the same in every lane", LINE_INFO());
            }
            // linear between the steps, held beyond the tables
            const auto lower = metalIOR(Metal::Au, Float8(static_cast<Float>(500)));
            const auto upper = metalIOR(Metal::Au, Float8(static_cast<Float>(505)));
            const auto between = metalIOR(Metal::Au, Float8(static_cast<Float>(502)));
            Assert::AreEqual(
                x1(lower.n) + static_cast<Float>(0.4) * (x1(upper.n) - x1(lower.n)), x1(between.n),
                static_cast<Float>(1e-5), L"linear", LINE_INFO()
            );
            Assert::AreEqual(
                x1(metalIOR(Metal::Au, Float8(static_cast<Float>(1100))).k),
                x1(metalIOR(Metal::Au, Float8(static_cast<Float>(1200))).k), L"held", LINE_INFO()
            );
        }

        TEST_METHOD(goesOnBeyondTheVisible)
        {
            // Johnson and Christy's and Rakic's measurements there (nm, n, k), linear between the tables' 20 nm steps
            struct Measured
            {
                Metal metal;
                Float wavelength;
                Float n;
                Float k;
            };
            const Measured measurements[] = {
                {Metal::Cu, static_cast<Float>(1088), static_cast<Float>(0.36), static_cast<Float>(7.217)},
                {Metal::Au, static_cast<Float>(892), static_cast<Float>(0.17), static_cast<Float>(5.663)},
                {Metal::Ag, static_cast<Float>(821.1), static_cast<Float>(0.04), static_cast<Float>(5.727)},
                {Metal::Ag, static_cast<Float>(342.5), static_cast<Float>(0.14), static_cast<Float>(1.142)},
            };
            for (const auto& [metal, wavelength, n, k] : measurements)
            {
                const auto ior = metalIOR(metal, Float8(wavelength));
                Assert::AreEqual(n, x1(ior.n), static_cast<Float>(0.05), L"n", LINE_INFO());
                Assert::AreEqual(k, x1(ior.k), static_cast<Float>(0.05), L"k", LINE_INFO());
            }
            // without a jump where the tables meet
            for (const auto metal : Metals)
            {
                for (const auto edge : {380.0, 780.0})
                {
                    const auto below = metalIOR(metal, Float8(static_cast<Float>(edge - 0.01)));
                    const auto above = metalIOR(metal, Float8(static_cast<Float>(edge + 0.01)));
                    Assert::AreEqual(x1(below.n), x1(above.n), static_cast<Float>(0.001), L"n's edge", LINE_INFO());
                    Assert::AreEqual(x1(below.k), x1(above.k), static_cast<Float>(0.001), L"k's edge", LINE_INFO());
                }
            }
            // in the infrared gold and copper are as bright as silver, silver dark in the ultraviolet
            const auto gold = metalReflectancesBeyond(Metal::Au, One<Float>());
            const auto silver = metalReflectancesBeyond(Metal::Ag, One<Float>());
            Assert::AreEqual(MetalBeyondSize, gold.size(), L"every 10 nm", LINE_INFO());
            Assert::IsTrue(gold.back() > static_cast<Float>(0.96), L"gold at 1100 nm", LINE_INFO());
            Assert::IsTrue(silver[2] < static_cast<Float>(0.15), L"silver at 320 nm", LINE_INFO());
        }

        TEST_METHOD(copperDipsInTheYellow)
        {
            const auto blue = metalIOR(Metal::Cu, Float8(static_cast<Float>(450)));
            const auto yellow = metalIOR(Metal::Cu, Float8(static_cast<Float>(580)));
            Assert::IsTrue(x1(yellow.n) < static_cast<Float>(0.75) * x1(blue.n), L"n lower at 580 nm", LINE_INFO());
        }

        TEST_METHOD(reflectsByTheExactEquationsOfItsIndex)
        {
            // along the normal ((n - 1)^2 + k^2) / ((n + 1)^2 + k^2), all at a grazing angle
            for (const auto metal : Metals)
            {
                const auto normal = metalReflectances(metal, One<Float>());
                const auto grazing = metalReflectances(metal, Zero<Float>());
                Assert::AreEqual(MetalTableSize, normal.size(), L"a value per step", LINE_INFO());
                for (auto i = Zero<ASizeT>(); i < MetalTableSize; i += 16)
                {
                    const auto wavelength = MetalTableFirst + static_cast<Float>(i) * MetalTableStep;
                    const auto [n, k] = metalIOR(metal, Float8(wavelength));
                    const auto expected =
                        (sqr(x1(n) - One<Float>()) + sqr(x1(k))) / (sqr(x1(n) + One<Float>()) + sqr(x1(k)));
                    Assert::AreEqual(expected, normal[i], static_cast<Float>(1e-5), L"F0", LINE_INFO());
                    Assert::AreEqual(One<Float>(), grazing[i], static_cast<Float>(1e-5), L"grazing", LINE_INFO());
                }
            }
        }

        TEST_METHOD(goldAndCopperTakeTheirColoursFromTheTables)
        {
            // D65's white point, and the measured metals' F0 under D65 (reference: a script over the same tables)
            const auto whiteX = static_cast<Float>(0.3127);
            const auto whiteY = static_cast<Float>(0.329);
            const auto gold = chromaticity(metalReflectances(Metal::Au, One<Float>()));
            Assert::AreEqual(static_cast<Float>(0.382), x(gold), static_cast<Float>(0.003), L"gold x", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.389), y(gold), static_cast<Float>(0.003), L"gold y", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.768), z(gold), static_cast<Float>(0.005), L"gold Y", LINE_INFO());
            // yellow: as far towards x as towards y
            Assert::IsTrue(x(gold) - whiteX > static_cast<Float>(0.05), L"gold yellow (x)", LINE_INFO());
            Assert::IsTrue(y(gold) - whiteY > static_cast<Float>(0.05), L"gold yellow (y)", LINE_INFO());
            // reddish: more than twice as far towards x
            const auto copper = chromaticity(metalReflectances(Metal::Cu, One<Float>()));
            Assert::IsTrue(x(copper) - whiteX > static_cast<Float>(0.035), L"copper red (x)", LINE_INFO());
            Assert::IsTrue(x(copper) - whiteX > Two<Float>() * (y(copper) - whiteY), L"copper reddish", LINE_INFO());
            // silver white and bright
            const auto silver = chromaticity(metalReflectances(Metal::Ag, One<Float>()));
            Assert::AreEqual(whiteX, x(silver), static_cast<Float>(0.005), L"silver x", LINE_INFO());
            Assert::AreEqual(whiteY, y(silver), static_cast<Float>(0.005), L"silver y", LINE_INFO());
            Assert::IsTrue(z(silver) > static_cast<Float>(0.95), L"silver Y", LINE_INFO());
        }

        TEST_METHOD(edgedLobeFollowsTheExactEquations)
        {
            // F82-tint within 0.05 of the exact equations at every angle and wavelength; Schlick's curve alone far
            // above them near grazing angles (iron, aluminium)
            const auto weight = One<SpectralVector>();
            auto schlickWorst = Zero<Float>();
            for (const auto metal : Metals)
            {
                const auto f0 = metalReflectances(metal, One<Float>());
                const auto f82 = metalReflectances(metal, brdf::SpecularFresnel::EdgeCosine);
                for (auto step = 1; step <= 50; ++step)
                {
                    const auto cosine = static_cast<Float>(step) / static_cast<Float>(50);
                    const auto exact = metalReflectances(metal, cosine);
                    for (auto first = Zero<ASizeT>(); first + 8 <= MetalTableSize; first += 8)
                    {
                        const auto edged = brdf::SpecularFresnel::opaque(weight, block(f0, first), block(f82, first));
                        const auto schlick = brdf::SpecularFresnel::opaque(weight, block(f0, first));
                        const auto expected = block(exact, first);
                        Assert::IsTrue(
                            spectralMax(abs(edged.reflectance(Float4(cosine)) - expected)) < static_cast<Float>(0.05),
                            L"F82-tint", LINE_INFO()
                        );
                        schlickWorst =
                            std::max(schlickWorst, spectralMax(schlick.reflectance(Float4(cosine)) - expected));
                    }
                }
                // meets the exact reflectance at its edge
                const auto edged = brdf::SpecularFresnel::opaque(weight, block(f0, 40), block(f82, 40));
                Assert::AreEqual(
                    f82[40], x1(edged.reflectance(Float4(brdf::SpecularFresnel::EdgeCosine))), static_cast<Float>(1e-5),
                    L"at the edge", LINE_INFO()
                );
            }
            Assert::IsTrue(schlickWorst > static_cast<Float>(0.15), L"Schlick's curve alone", LINE_INFO());
        }

        TEST_METHOD(edgedLobeReflectsNoMoreThanArrives)
        {
            // Schlick's curve less the edge term isn't bounded by itself: an edge reflectance above Schlick's (a
            // conductor of little extinction, n 0.2 and k 0.5) gives 1.017 between grazing and the edge, and a path
            // that gains light at a reflection isn't cut. The metals' tables stay within 0 and 1 at every angle
            const auto weight = One<SpectralVector>();
            constexpr auto Steps = 400;
            for (const auto metal : Metals)
            {
                const auto f0 = metalReflectances(metal, One<Float>());
                const auto f82 = metalReflectances(metal, brdf::SpecularFresnel::EdgeCosine);
                for (auto first = Zero<ASizeT>(); first < MetalTableSize; first += 8)
                {
                    // the last block ends with the table
                    const auto from = std::min(first, MetalTableSize - 8);
                    const auto edged = brdf::SpecularFresnel::opaque(weight, block(f0, from), block(f82, from));
                    for (auto step = 0; step <= Steps; ++step)
                    {
                        const auto cosine = static_cast<Float>(step) / static_cast<Float>(Steps);
                        const auto reflectance = edged.reflectance(Float4(cosine));
                        Assert::IsTrue(
                            spectralMax(reflectance) <= One<Float>() + static_cast<Float>(1e-6), L"at most 1",
                            LINE_INFO()
                        );
                        Assert::IsTrue(
                            spectralMax(Zero<SpectralVector>() - reflectance) <= Zero<Float>(), L"at least 0",
                            LINE_INFO()
                        );
                    }
                }
            }
        }

        TEST_METHOD(edgedLobesMeanAlbedoIsTheMeanOfItsDirectionalAlbedo)
        {
            // the cosine-weighted mean of the compensated directional albedo at the tables' cosines (their cells'
            // centers) is the mean the tables give; no more than the light at any cosine (the compensation)
            const auto f0 = metalReflectances(Metal::Fe, One<Float>());
            const auto f82 = metalReflectances(Metal::Fe, brdf::SpecularFresnel::EdgeCosine);
            const auto lobe = brdf::SpecularFresnel::opaque(One<SpectralVector>(), block(f0, 32), block(f82, 32));
            const auto steps = static_cast<Float>(brdf::SpecularAlbedo::CosineSteps);
            for (const auto roughness : {Zero<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.8)})
            {
                auto mean = Zero<SpectralVector>();
                for (auto i = Zero<ASizeT>(); i < brdf::SpecularAlbedo::CosineSteps; ++i)
                {
                    const auto cosine = (static_cast<Float>(i) + Half<Float>()) / steps;
                    const auto albedo = lobe.directionalAlbedo(cosine, roughness);
                    Assert::IsTrue(spectralMax(albedo) <= One<Float>(), L"at most the light", LINE_INFO());
                    mean = mean + albedo * SpectralVector(Two<Float>() * cosine / steps);
                }
                const auto average = lobe.averageAlbedo(roughness);
                Assert::AreEqual(x1(mean), x1(average), static_cast<Float>(1e-4), L"first wavelength", LINE_INFO());
                Assert::AreEqual(x8(mean), x8(average), static_cast<Float>(1e-4), L"last wavelength", LINE_INFO());
            }
            // and less than Schlick's lobe of the same F0, whose curve lies above the edge
            const auto schlick = brdf::SpecularFresnel::opaque(One<SpectralVector>(), block(f0, 32));
            Assert::IsTrue(
                x1(lobe.averageAlbedo(static_cast<Float>(0.3))) < x1(schlick.averageAlbedo(static_cast<Float>(0.3))),
                L"below Schlick's", LINE_INFO()
            );
        }
    };
}
