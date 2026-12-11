#include "raytracing_tests.h"
#include "raytracing/shading/spectral/Dispersion.h"

#include <vectorization.h>

#include <array>
#include <cmath>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    namespace
    {
        constexpr std::array Glasses{Glass::BK7, Glass::F2, Glass::SF11, Glass::Water, Glass::Diamond};

        // The indices at the d line (lane 0), the F line (lane 1) and the C line (lane 2) of a material of index nd
        [[nodiscard]] SpectralVector fraunhoferIndices(const Dispersion& dispersion, const Float nd)
        {
            return dispersion.indicesAt(
                nd, Float8(
                        Float4(Dispersion::LambdaD, Dispersion::LambdaF, Dispersion::LambdaC, Dispersion::LambdaD),
                        Float4(Dispersion::LambdaD)
                    )
            );
        }

        // (n_d - 1) / (n_F - n_C) of the indices
        [[nodiscard]] Float abbeNumberOf(const SpectralVector& indices)
        {
            return (indices[0] - One<Float>()) / (indices[1] - indices[2]);
        }
    }

    TEST_CLASS(DispersionTest)
    {
    public:
        TEST_METHOD(crownGlassRefractsBlueMoreThanRed)
        {
            const auto indices = fraunhoferIndices(Dispersion::of(Glass::BK7), Dispersion::indexOf(Glass::BK7));
            Assert::IsTrue(indices[2] < indices[1], L"n_C below n_F", LINE_INFO());
            // N-BK7's catalog Abbe number
            Assert::AreEqual(
                static_cast<Float>(64.17), abbeNumberOf(indices), static_cast<Float>(64.17 * 0.005), L"V_d",
                LINE_INFO()
            );
        }

        TEST_METHOD(namedGlassesHaveTheirIndicesAndAbbeNumbers)
        {
            // SCHOTT's catalog for N-BK7, F2 and SF11; water (Daimon and Masumura) and diamond (Peter) by their
            // Sellmeier equations
            constexpr std::array<double, 5> Indices{1.5168, 1.62004, 1.78472, 1.3334, 2.4175};
            constexpr std::array<double, 5> AbbeNumbers{64.17, 36.37, 25.76, 55.76, 55.30};
            for (auto glass = Zero<ASizeT>(); glass < Glasses.size(); ++glass)
            {
                const auto nd = Dispersion::indexOf(Glasses[glass]);
                Assert::AreEqual(static_cast<Float>(Indices[glass]), nd, static_cast<Float>(5e-4), L"n_d", LINE_INFO());
                Assert::AreEqual(
                    static_cast<Float>(AbbeNumbers[glass]), Dispersion::abbeNumberOf(Glasses[glass]),
                    static_cast<Float>(AbbeNumbers[glass] * 0.005), L"V_d", LINE_INFO()
                );
                // the d line's own index, whatever the curve
                Assert::AreEqual(
                    nd, fraunhoferIndices(Dispersion::of(Glasses[glass]), nd)[0], static_cast<Float>(1e-6),
                    L"n at the d line", LINE_INFO()
                );
            }
        }

        TEST_METHOD(indicesFallWithTheWavelength)
        {
            // 380 to 730 nm, 50 nm apart, as a context's lanes
            const auto wavelengths = Float8(static_cast<Float>(380))
                + Float8(static_cast<Float>(50)) * Float8(Float4(Zero<Float>(), One<Float>(), Two<Float>(),
                                                                 static_cast<Float>(3)),
                                                          Float4(static_cast<Float>(4), static_cast<Float>(5),
                                                                 static_cast<Float>(6), static_cast<Float>(7)));
            for (const auto glass : Glasses)
            {
                const auto indices = Dispersion::of(glass).indicesAt(Dispersion::indexOf(glass), wavelengths);
                for (auto lane = One<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::IsTrue(indices[lane] < indices[lane - 1], L"falling", LINE_INFO());
                }
            }
            const auto cauchy = Dispersion::abbe(static_cast<Float>(40)).indicesAt(OneHalf<Float>(), wavelengths);
            for (auto lane = One<ASizeT>(); lane < 8; ++lane)
            {
                Assert::IsTrue(cauchy[lane] < cauchy[lane - 1], L"falling", LINE_INFO());
            }
        }

        TEST_METHOD(cauchysLawKeepsTheIndexAndTheAbbeNumber)
        {
            for (const auto abbeNumber : {static_cast<Float>(20), static_cast<Float>(40), static_cast<Float>(90)})
            {
                for (const auto nd : {static_cast<Float>(1.33), OneHalf<Float>(), static_cast<Float>(2.4)})
                {
                    const auto indices = fraunhoferIndices(Dispersion::abbe(abbeNumber), nd);
                    Assert::AreEqual(nd, indices[0], static_cast<Float>(1e-6), L"n_d", LINE_INFO());
                    Assert::AreEqual(
                        abbeNumber, abbeNumberOf(indices), abbeNumber * static_cast<Float>(1e-3), L"V_d", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(aGlassAtAnotherIndexKeepsItsAbbeNumber)
        {
            // the curve scales with n_d - 1: an index edited in the scene model keeps the glass's dispersion
            const auto indices = fraunhoferIndices(Dispersion::of(Glass::F2), static_cast<Float>(1.7));
            Assert::AreEqual(
                Dispersion::abbeNumberOf(Glass::F2), abbeNumberOf(indices), static_cast<Float>(0.01), L"V_d",
                LINE_INFO()
            );
        }

        TEST_METHOD(cauchysLawKeepsItsIndicesAbove0AboveTheLeastAbbeNumber)
        {
            // above an index of 1 the long end falls to 0 first, below it the short end; a little above the least
            // Abbe number every index is above 0, a little below one isn't, and the index range of either Abbe number
            // has the index inside or outside
            const auto margin = static_cast<Float>(1e-3);
            for (const auto nd : {static_cast<Float>(0.345), static_cast<Float>(0.9), static_cast<Float>(1.33),
                                  OneHalf<Float>(), static_cast<Float>(2.4)})
            {
                const auto least = Dispersion::leastAbbeNumber(nd);
                const auto above = least * (One<Float>() + margin);
                const auto below = least * (One<Float>() - margin);
                Assert::IsTrue(Dispersion::abbe(above).keepsIndicesPositive(nd), L"above", LINE_INFO());
                Assert::IsFalse(Dispersion::abbe(below).keepsIndicesPositive(nd), L"below", LINE_INFO());
                const auto inside = Dispersion::indexRangeOf(above);
                Assert::IsTrue(x(inside) < nd && nd < y(inside), L"inside the range", LINE_INFO());
                const auto outside = Dispersion::indexRangeOf(below);
                Assert::IsFalse(x(outside) < nd && nd < y(outside), L"outside the range", LINE_INFO());
            }
            Assert::AreEqual(Zero<Float>(), Dispersion::leastAbbeNumber(One<Float>()), L"an index of 1", LINE_INFO());
            // N-BK7's index takes down to 0.22
            Assert::AreEqual(
                static_cast<Float>(0.2236), Dispersion::leastAbbeNumber(Dispersion::indexOf(Glass::BK7)),
                static_cast<Float>(1e-3), L"N-BK7's index", LINE_INFO()
            );
            Assert::IsTrue(
                std::isinf(y(Dispersion::indexRangeOf(static_cast<Float>(30)))), L"any above 1", LINE_INFO()
            );
            for (const auto glass : Glasses)
            {
                Assert::IsTrue(
                    Dispersion::of(glass).keepsIndicesPositive(Dispersion::indexOf(glass)), L"a glass", LINE_INFO()
                );
            }
        }

        TEST_METHOD(aLawsIndexRangeIsItsDomain)
        {
            // Cauchy's law's range is that of its Abbe number; a glass's lower bound has the visible indices just above
            // 0 or not, and no upper bound (its curve stays above -1 at the long end); without dispersion any index
            // above 0
            for (const auto abbeNumber : {OneHalf<Float>(), static_cast<Float>(30)})
            {
                const auto range = Dispersion::abbe(abbeNumber).indexRange();
                const auto expected = Dispersion::indexRangeOf(abbeNumber);
                Assert::AreEqual(x(expected), x(range), x(expected) * static_cast<Float>(1e-5), L"lower", LINE_INFO());
                Assert::IsTrue(
                    std::isinf(y(expected)) ? std::isinf(y(range))
                                            : std::abs(y(range) - y(expected)) < y(expected) * static_cast<Float>(1e-5),
                    L"upper", LINE_INFO()
                );
            }
            const auto margin = static_cast<Float>(1e-3);
            const auto ends = Float4(LAMBDA_MIN, LAMBDA_MAX, LAMBDA_MIN, LAMBDA_MAX);
            for (const auto glass : Glasses)
            {
                const auto dispersion = Dispersion::of(glass);
                const auto range = dispersion.indexRange();
                Assert::IsTrue(x(range) > Zero<Float>() && x(range) < One<Float>(), L"a lower bound", LINE_INFO());
                Assert::IsTrue(std::isinf(y(range)), L"no upper bound", LINE_INFO());
                const auto above = dispersion.indicesAt(x(range) * (One<Float>() + margin), Float8(ends, ends));
                const auto below = dispersion.indicesAt(x(range) * (One<Float>() - margin), Float8(ends, ends));
                Assert::IsTrue(allTrue(above > Zero<Float8>()), L"above it", LINE_INFO());
                Assert::IsFalse(allTrue(below > Zero<Float8>()), L"below it", LINE_INFO());
                Assert::IsTrue(dispersion.keepsIndicesPositive(x(range) * (One<Float>() + margin)), L"in", LINE_INFO());
                Assert::IsFalse(dispersion.keepsIndicesPositive(x(range) * (One<Float>() - margin)), L"out", LINE_INFO());
            }
            const auto none = Dispersion().indexRange();
            Assert::AreEqual(Zero<Float>(), x(none), L"none's lower bound", LINE_INFO());
            Assert::IsTrue(std::isinf(y(none)), L"none's upper bound", LINE_INFO());
        }

        TEST_METHOD(withoutDispersionTheIndexIsTheSameEverywhere)
        {
            const auto none = Dispersion();
            Assert::IsFalse(none.disperses(), L"none", LINE_INFO());
            Assert::IsFalse(Dispersion::abbe(Zero<Float>()).disperses(), L"no Abbe number", LINE_INFO());
            Assert::IsTrue(Dispersion::abbe(static_cast<Float>(50)).disperses(), L"Cauchy", LINE_INFO());
            Assert::IsTrue(Dispersion::of(Glass::Water).disperses(), L"a glass", LINE_INFO());
            const auto indices = fraunhoferIndices(none, static_cast<Float>(1.4));
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(static_cast<Float>(1.4), indices[lane], L"n_d", LINE_INFO());
            }
        }
    };
}
