#include "shading_tests.h"

#include <array>
#include <cmath>
#include <random>

namespace shading::test
{
    static constexpr auto PI = static_cast<Float>(3.14159265358979323846);

    TEST_CLASS (GGXTest)
    {
        public
        :
        TEST_METHOD(ggxDNormalizesAtNoHOne)
        {
            const auto d = ggxD(One<Float>(), Half<Float>());
            const auto expected = One<Float>() / (PI * static_cast<Float>(0.25));
            Assert::AreEqual(expected, d, static_cast<Float>(1e-5), L"D at NoH=1", LINE_INFO());
        }

        TEST_METHOD(ggxDPeakDecreasesWithRoughness)
        {
            const auto dSharp = ggxD(One<Float>(), static_cast<Float>(0.1));
            const auto dRough = ggxD(One<Float>(), static_cast<Float>(0.9));
            Assert::IsTrue(dSharp > dRough, L"sharper peak at low alpha", LINE_INFO());
        }

        TEST_METHOD(ggxDNonNegative)
        {
            // 0 to 1 in steps of 0.1
            for (auto step = Zero<ASizeT>(); step <= 10; ++step)
            {
                const auto NoH = static_cast<Float>(step) * static_cast<Float>(0.1);
                const auto d = ggxD(NoH, Half<Float>());
                Assert::IsTrue(d >= Zero<Float>(), L"D always non-negative", LINE_INFO());
            }
        }

        TEST_METHOD(ggxG_smithNonNegative)
        {
            // 0.1 to 1 in steps of 0.1
            for (auto step = One<ASizeT>(); step <= 10; ++step)
            {
                const auto a = static_cast<Float>(step) * static_cast<Float>(0.1);
                const auto g = ggxG_smith(Half<Float>(), Half<Float>(), a);
                Assert::IsTrue(g >= Zero<Float>(), L"G always non-negative", LINE_INFO());
            }
        }

        TEST_METHOD(ggxG_smithMaxAtGrazingIsBounded)
        {
            const auto g = ggxG_smith(One<Float>(), One<Float>(), Half<Float>());
            Assert::IsTrue(g <= One<Float>() + static_cast<Float>(1e-5), L"G bounded by 1", LINE_INFO());
        }

        TEST_METHOD(ggxG_smithZeroWhenLBelowHorizon)
        {
            const auto g = ggxG_smith(Half<Float>(), Zero<Float>(), Half<Float>());
            Assert::AreEqual(Zero<Float>(), g, static_cast<Float>(1e-7), L"G=0 when NoL=0", LINE_INFO());
        }

        TEST_METHOD(evaluateGGXNonNegative)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(Float4{Zero<Float>(), One<Float>(), static_cast<Float>(0.3), Zero<Float>()});
            const auto L =
                normalize3(Float4{static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()});
            const auto F0 = zeroW(Float4(static_cast<Float>(0.04)));

            const auto brdf = evaluateGGX(N, V, L, F0, Half<Float>());

            Assert::IsTrue(x(brdf) >= Zero<Float>(), L"BRDF R >= 0", LINE_INFO());
            Assert::IsTrue(y(brdf) >= Zero<Float>(), L"BRDF G >= 0", LINE_INFO());
            Assert::IsTrue(z(brdf) >= Zero<Float>(), L"BRDF B >= 0", LINE_INFO());
        }

        TEST_METHOD(evaluateGGXZeroBelowHorizon)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(OneY<Float4>());
            const auto L = normalize3(Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
            const auto F0 = zeroW(Float4(static_cast<Float>(0.04)));

            const auto brdf = evaluateGGX(N, V, L, F0, Half<Float>());

            Assert::AreEqual(Zero<Float>(), x(brdf), static_cast<Float>(1e-7), L"zero below horizon", LINE_INFO());
        }

        TEST_METHOD(ggxEnergyConservation)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(Float4{Zero<Float>(), One<Float>(), static_cast<Float>(0.3), Zero<Float>()});
            const auto F0 = zeroW(One<Float4>());
            const auto alpha = Half<Float>();

            std::mt19937 rng(42);
            std::uniform_real_distribution<Float> dist(Zero<Float>(), One<Float>());

            auto sum = Zero<Float>();
            constexpr int N_SAMPLES = 4096;
            for (int i = 0; i < N_SAMPLES; ++i)
            {
                const auto u1 = dist(rng);
                const auto u2 = dist(rng);
                const auto theta = std::acos(std::sqrt(One<Float>() - u1));
                const auto phi = Two<Float>() * PI * u2;
                const auto L = Float4{
                    std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi), Zero<Float>()
                };
                const auto NoL = std::max(dot3(N, L), Zero<Float>());
                if (NoL <= Zero<Float>())
                    continue;

                const auto brdf = evaluateGGX(N, V, L, F0, alpha);
                sum += x(brdf) * NoL * Two<Float>() * PI;
            }
            sum /= static_cast<Float>(N_SAMPLES);

            Assert::IsTrue(sum <= One<Float>() + static_cast<Float>(0.05), L"energy conservation", LINE_INFO());
        }

        TEST_METHOD(pdfGGXIsTheDensityOfSampleGGX)
        {
            // the share of sampled directions above the surface is the density's integral over the hemisphere
            const Float4 N{OneY<Float4>()};
            const auto V = normalize3(Float4{Zero<Float>(), Half<Float>(), static_cast<Float>(0.866), Zero<Float>()});
            const auto alpha = Half<Float>();
            std::mt19937 rng(11);
            std::uniform_real_distribution<Float> uniform(Zero<Float>(), One<Float>());
            constexpr int Samples = 1 << 16;
            auto above = 0;
            for (auto i = 0; i < Samples; ++i)
            {
                const auto L = sampleGGX(N, V, Float4{uniform(rng), uniform(rng), Zero<Float>(), Zero<Float>()}, alpha);
                above += dot3(N, L) > Zero<Float>() ? 1 : 0;
            }

            constexpr int Steps = 600;
            auto integral = 0.0;
            for (auto i = 0; i < Steps; ++i)
            {
                const auto theta = 0.5 * PI * (i + 0.5) / Steps;
                for (auto j = 0; j < 2 * Steps; ++j)
                {
                    const auto phi = PI * (j + 0.5) / Steps;
                    const auto L = Float4{
                        static_cast<Float>(std::sin(theta) * std::cos(phi)), static_cast<Float>(std::cos(theta)),
                        static_cast<Float>(std::sin(theta) * std::sin(phi)), Zero<Float>()
                    };
                    const auto H = normalize3(V + L);
                    integral += static_cast<double>(pdfGGX(dot3(N, V), dot3(N, H), alpha)) * std::sin(theta);
                }
            }
            integral *= (0.5 * PI / Steps) * (PI / Steps);
            Assert::AreEqual(static_cast<double>(above) / Samples, integral, 0.01, L"density of the samples",
                             LINE_INFO());
            Assert::IsTrue(integral < 1.0, L"some directions go below the surface", LINE_INFO());
        }

        TEST_METHOD(sampleGGXReflectsAboutTheSampledNormal)
        {
            const Float4 N{OneY<Float4>()};
            const auto V = normalize3(
                Float4{static_cast<Float>(0.3), static_cast<Float>(0.8), static_cast<Float>(0.2), Zero<Float>()}
            );
            for (const auto x : std::array{static_cast<Float>(0.1), Half<Float>(), static_cast<Float>(0.9)})
            {
                const auto xi = Float4{x, One<Float>() - x, Zero<Float>(), Zero<Float>()};
                const auto H = sampleGGXNormal(N, V, xi, static_cast<Float>(0.4));
                Assert::AreEqual(One<Float>(), length3(H), static_cast<Float>(1e-5), L"a unit normal", LINE_INFO());
                Assert::IsTrue(dot3(H, V) > Zero<Float>(), L"visible from V", LINE_INFO());
                const auto L = sampleGGX(N, V, xi, static_cast<Float>(0.4));
                const auto mirrored = reflect(-V, H);
                Assert::AreEqual(
                    Zero<Float>(), length3(L - mirrored), static_cast<Float>(1e-5), L"the mirrored direction",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(roughRefractionSpreadsAroundTheMirrorRefraction)
        {
            // glass entered at 45 degrees: through the sampled microfacet normals the refracted directions gather around
            // the smooth surface's, the closer the smoother
            const Float4 N{OneY<Float4>()};
            const auto incident = normalize3(Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
            const auto eta = Float4{static_cast<Float>(1.0 / 1.5)};
            const auto smooth = refractEta(incident, N, dotv(N, incident), eta);
            const auto meanCosine = [&](const Float alpha)
            {
                std::mt19937 rng(5);
                std::uniform_real_distribution<Float> uniform(Zero<Float>(), One<Float>());
                auto sum = Zero<Float>();
                for (auto i = 0; i < 256; ++i)
                {
                    const auto H = sampleGGXNormal(
                        N, -incident, Float4{uniform(rng), uniform(rng), Zero<Float>(), Zero<Float>()}, alpha
                    );
                    const auto refracted = refractEta(incident, H, dotv(H, incident), eta);
                    Assert::AreEqual(
                        One<Float>(), length3(refracted), static_cast<Float>(1e-4),
                        L"no total reflection entering glass", LINE_INFO()
                    );
                    sum += dot3(refracted, smooth);
                }
                return sum / static_cast<Float>(256);
            };
            const auto smoothSpread = meanCosine(static_cast<Float>(0.05));
            const auto roughSpread = meanCosine(Half<Float>());
            Assert::IsTrue(smoothSpread > static_cast<Float>(0.99), L"close to the mirror refraction", LINE_INFO());
            Assert::IsTrue(
                roughSpread < smoothSpread - static_cast<Float>(0.02), L"spread by the roughness", LINE_INFO()
            );
        }

        TEST_METHOD(smithG1IsOneAtNormalIncidence)
        {
            Assert::AreEqual(
                One<Float>(), smithG1(One<Float>(), Half<Float>()), static_cast<Float>(1e-6), L"no masking straight on",
                LINE_INFO()
            );
            Assert::IsTrue(
                smithG1(static_cast<Float>(0.1), Half<Float>()) < smithG1(Half<Float>(), Half<Float>()),
                L"more masking at grazing angles", LINE_INFO()
            );
        }

        TEST_METHOD(sampleGGXProducesValidDirections)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(Float4{Zero<Float>(), One<Float>(), static_cast<Float>(0.3), Zero<Float>()});

            std::mt19937 rng(123);
            std::uniform_real_distribution<Float> dist(Zero<Float>(), One<Float>());

            for (int i = 0; i < 100; ++i)
            {
                const auto xi = Float4{dist(rng), dist(rng), Zero<Float>(), Zero<Float>()};
                const auto L = sampleGGX(N, V, xi, Half<Float>());
                const auto len = length3(L);

                Assert::AreEqual(
                    One<Float>(), len, static_cast<Float>(1e-5), L"sampled direction is unit length", LINE_INFO()
                );
            }
        }

        TEST_METHOD(evaluateGGX_DGMatchesFullWithoutFresnel)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(Float4{static_cast<Float>(0.3), One<Float>(), Zero<Float>(), Zero<Float>()});
            const auto L = normalize3(Float4{static_cast<Float>(-0.3), One<Float>(), Zero<Float>(), Zero<Float>()});
            const auto F0 = zeroW(One<Float4>());

            const auto H = normalize3(V + L);
            const auto full = evaluateGGX(N, V, L, F0, Half<Float>());
            const auto dg = evaluateGGX_DG(dot3(N, V), dot3(N, L), dot3(N, H), Half<Float>());

            Assert::AreEqual(x(full), dg, static_cast<Float>(1e-5), L"DG matches full when F0=1", LINE_INFO());
        }

        TEST_METHOD(ggxVSmithIsGeometryOverFourNoVNoL)
        {
            const auto cosines = std::array{
                static_cast<Float>(0.05), static_cast<Float>(0.3), static_cast<Float>(0.7), One<Float>()
            };
            const auto alphas = std::array{static_cast<Float>(0.1), Half<Float>(), One<Float>()};
            for (const auto alpha : alphas)
            {
                for (const auto NoV : cosines)
                {
                    for (const auto NoL : cosines)
                    {
                        const auto expected = ggxG_smith(NoV, NoL, alpha) / (static_cast<Float>(4) * NoV * NoL);
                        Assert::AreEqual(expected, ggxV_smith(NoV, NoL, alpha), expected * static_cast<Float>(1e-5),
                                         L"V = G / (4 NoV NoL)", LINE_INFO());
                    }
                }
            }
        }

        TEST_METHOD(evaluateGGX_DGZeroBelowHorizon)
        {
            const auto N = OneY<Float4>();
            const auto V = normalize3(OneY<Float4>());
            const auto L = normalize3(Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
            const auto H = N; // V + L is zero here, so the half vector is undefined; it is unused below the horizon
            const auto NoL = max(dot3(N, L), Zero<Float>());

            Assert::AreEqual(
                Zero<Float>(), evaluateGGX_DG(dot3(N, V), NoL, dot3(N, H), Half<Float>()), L"zero below horizon",
                LINE_INFO()
            );
        }

        TEST_METHOD(schlickFresnelSpectralAtNormalIncidence)
        {
            const auto F0 = Float8(static_cast<Float>(0.04));
            const auto result = schlickFresnelSpectral(F0, One<Float8>());

            Assert::AreEqual(
                static_cast<Float>(0.04), x1(result), static_cast<Float>(1e-5), L"F(0°) = F0", LINE_INFO()
            );
        }

        TEST_METHOD(schlickFresnelSpectralAtGrazing)
        {
            const auto F0 = Float8(static_cast<Float>(0.04));
            const auto result = schlickFresnelSpectral(F0, Zero<Float8>());

            Assert::AreEqual(One<Float>(), x1(result), static_cast<Float>(1e-5), L"F(90°) = 1", LINE_INFO());
        }

        TEST_METHOD(laneTermsMatchTheScalarOnes)
        {
            // 8 cosines in lanes against the scalar functions, for a smooth and a rough lobe
            alignas(YMM_ALIGNMENT) const auto cosines = std::array{
                static_cast<Float>(0.05), static_cast<Float>(0.2), static_cast<Float>(0.35), Half<Float>(),
                static_cast<Float>(0.65), static_cast<Float>(0.8), static_cast<Float>(0.95), One<Float>()
            };
            alignas(YMM_ALIGNMENT) const auto halfCosines = std::array{
                One<Float>(), static_cast<Float>(0.99), static_cast<Float>(0.9), static_cast<Float>(0.7), Half<Float>(),
                static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>()
            };
            for (const auto alpha : std::array{static_cast<Float>(0.05), static_cast<Float>(0.4), One<Float>()})
            {
                const auto NoV = static_cast<Float>(0.6);
                alignas(YMM_ALIGNMENT) Float D[8], G[8], Vis[8], DG[8], G1[8], pdf[8];
                store(ggxD(Float8(halfCosines.data()), alpha), D);
                store(ggxG_smith(NoV, Float8(cosines.data()), alpha), G);
                store(ggxV_smith(NoV, Float8(cosines.data()), alpha), Vis);
                store(evaluateGGX_DG(NoV, Float8(cosines.data()), Float8(halfCosines.data()), alpha), DG);
                store(smithG1(Float8(cosines.data()), alpha), G1);
                store(pdfGGX(NoV, Float8(halfCosines.data()), alpha), pdf);
                for (auto lane = 0; lane < 8; ++lane)
                {
                    const auto tolerance = [](const Float expected)
                    {
                        return static_cast<Float>(1e-5) * (One<Float>() + std::abs(expected));
                    };
                    const auto expectedD = ggxD(halfCosines[lane], alpha);
                    Assert::AreEqual(expectedD, D[lane], tolerance(expectedD), L"D", LINE_INFO());
                    const auto expectedG = ggxG_smith(NoV, cosines[lane], alpha);
                    Assert::AreEqual(expectedG, G[lane], tolerance(expectedG), L"G2", LINE_INFO());
                    const auto expectedVis = ggxV_smith(NoV, cosines[lane], alpha);
                    Assert::AreEqual(expectedVis, Vis[lane], tolerance(expectedVis), L"V", LINE_INFO());
                    const auto expectedDG = evaluateGGX_DG(NoV, cosines[lane], halfCosines[lane], alpha);
                    Assert::AreEqual(expectedDG, DG[lane], tolerance(expectedDG), L"D G", LINE_INFO());
                    const auto expectedG1 = smithG1(cosines[lane], alpha);
                    Assert::AreEqual(expectedG1, G1[lane], tolerance(expectedG1), L"G1", LINE_INFO());
                    const auto expectedPdf = pdfGGX(NoV, halfCosines[lane], alpha);
                    Assert::AreEqual(expectedPdf, pdf[lane], tolerance(expectedPdf), L"pdf", LINE_INFO());
                }
            }
        }

        TEST_METHOD(laneBrdfIsZeroBelowTheSurface)
        {
            alignas(YMM_ALIGNMENT) Float DG[8];
            store(
                evaluateGGX_DG(
                    static_cast<Float>(0.6),
                    Float8(
                        -Half<Float>(), Zero<Float>(), Half<Float>(), NegativeOne<Float>(), One<Float>(),
                        static_cast<Float>(0.2), static_cast<Float>(-0.1), static_cast<Float>(0.9)
                    ),
                    Float8(static_cast<Float>(0.8)), static_cast<Float>(0.3)
                ),
                DG
            );
            for (const auto lane : {0, 1, 3, 6})
            {
                Assert::AreEqual(Zero<Float>(), DG[lane], L"no light from below", LINE_INFO());
            }
            for (const auto lane : {2, 4, 5, 7})
            {
                Assert::IsTrue(DG[lane] > Zero<Float>(), L"light from above", LINE_INFO());
            }
            store(
                evaluateGGX_DG(Zero<Float>(), Half<Float8>(), Float8(static_cast<Float>(0.8)), static_cast<Float>(0.3)),
                DG
            );
            Assert::AreEqual(Zero<Float>(), DG[0], L"seen edge-on", LINE_INFO());
        }
    };
}
