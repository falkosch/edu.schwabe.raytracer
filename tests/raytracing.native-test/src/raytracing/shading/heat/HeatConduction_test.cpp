#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/HeatConduction.h>

#include <vectorization.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::test
{
    TEST_CLASS (HeatConductionTest)
    {
        public
        :
        static constexpr auto Losses = static_cast<Float>(8);

        // Stone (solid), and steel of a millimetre
        static HeatConduction stone()
        {
            return {static_cast<Float>(2.8), static_cast<Float>(2.6e6)};
        }

        static HeatConduction steel()
        {
            return {static_cast<Float>(50), static_cast<Float>(3.5e6), static_cast<Float>(0.001)};
        }

        // exp(x^2) erfc(x), by the continued fraction beyond the exponential's range
        static double scaledErfc(const double x)
        {
            if (x < 5.0)
            {
                return std::exp(x * x) * std::erfc(x);
            }
            auto fraction = 0.0;
            for (auto term = 40; term > 0; --term)
            {
                fraction = term / 2.0 / (x + fraction);
            }
            return 1.0 / (std::sqrt(std::numbers::pi) * (x + fraction));
        }

        TEST_METHOD(aSolidFollowsItsStepResponse)
        {
            alignas(YMM_ALIGNMENT) const auto shares = floatArray({0.01, 0.1, 0.3, 0.5, 0.7, 0.9, 0.97, 0.995});
            const auto delays = stone().delays(Float8{shares.data()}, Losses);
            const auto effusivity = std::sqrt(2.8 * 2.6e6);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto x = 8.0 * std::sqrt(static_cast<double>(delays[lane])) / effusivity;
                const auto left = 1.0 - static_cast<double>(shares[lane]);
                Assert::AreEqual(left, scaledErfc(x), 0.004 * left, L"what is still to come", LINE_INFO());
            }
            Assert::IsTrue(delays[7] > static_cast<Float>(86400), L"a part older than a day", LINE_INFO());
        }

        TEST_METHOD(aSheetWarmsAsAWhole)
        {
            alignas(YMM_ALIGNMENT) const auto shares = floatArray({0.0, 0.1, 0.3, 0.5, 0.7, 0.9, 0.97, 0.995});
            const auto delays = steel().delays(Float8{shares.data()}, Losses);
            constexpr auto Settling = 3.5e6 * 0.001 / 8.0;
            for (auto lane = One<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                // (its first seconds go by how fast the heat gets in)
                const auto expected = -std::log(1.0 - static_cast<double>(shares[lane])) * Settling;
                Assert::IsTrue(delays[lane] <= static_cast<Float>(1.001 * expected), L"not later", LINE_INFO());
                if (lane > ASizeT{2})
                {
                    Assert::AreEqual(
                        expected, static_cast<double>(delays[lane]), 0.001 * expected, L"exponential", LINE_INFO()
                    );
                }
            }
            Assert::AreEqual(Zero<Float>(), delays[0], L"none before", LINE_INFO());
        }

        TEST_METHOD(heatSpreadsWithTheRootOfTheTime)
        {
            const auto spreads = stone().spreads(Float8(static_cast<Float>(3600)));
            Assert::AreEqual(
                static_cast<Float>(std::sqrt(2 * 2.8 / 2.6e6 * 3600)), spreads[0], static_cast<Float>(1e-4),
                L"9 cm in an hour", LINE_INFO()
            );
            Assert::AreEqual(
                Two<Float>() * spreads[0], stone().spreads(Float8(static_cast<Float>(4 * 3600)))[0],
                static_cast<Float>(1e-4), L"twice as far after four", LINE_INFO()
            );
        }

        // The exact answer to a wave is the mean of the wave over the delays: what the samples of the light take and
        // what the air's course gives are the same surface
        TEST_METHOD(theAnswerToAWaveIsItsMeanOverTheDelays)
        {
            constexpr auto Daily = static_cast<Float>(2.0 * std::numbers::pi / 86400.0);
            constexpr ASizeT Steps = 4096;
            for (const auto& conduction : {stone(), steel()})
            {
                auto cosine = 0.0;
                auto sine = 0.0;
                for (auto step = Zero<ASizeT>(); step < Steps; ++step)
                {
                    const auto share = (static_cast<Float>(step) + Half<Float>()) / static_cast<Float>(Steps);
                    const auto angle = static_cast<double>(Daily * conduction.delays(Float8(share), Losses)[0]);
                    cosine += std::cos(angle) / static_cast<double>(Steps);
                    sine += std::sin(angle) / static_cast<double>(Steps);
                }
                const auto response = conduction.response(Daily, Losses);
                Assert::AreEqual(cosine, static_cast<double>(x(response)), 0.02, L"in step", LINE_INFO());
                Assert::AreEqual(sine, static_cast<double>(y(response)), 0.02, L"behind", LINE_INFO());
            }
            const auto response = HeatConduction().response(Daily, Losses);
            Assert::IsTrue(allTrue(response == OneX<Float2>()), L"at once", LINE_INFO());
        }

        TEST_METHOD(sheetsPassHeatAndThickWallsDont)
        {
            const auto share = [](const double conductivity, const double thickness)
            {
                return HeatConduction{
                    static_cast<Float>(conductivity), static_cast<Float>(1e6), static_cast<Float>(thickness)
                }.farShare(Losses);
            };
            Assert::AreEqual(Half<Float>(), share(50, 0.001), static_cast<Float>(0.001), L"metal: half", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.13 / 0.02 / (8 + 2 * 0.13 / 0.02)), share(0.13, 0.02), static_cast<Float>(1e-5),
                L"a board", LINE_INFO()
            );
            Assert::IsTrue(share(1.35, 2.0) < static_cast<Float>(0.08), L"a thick wall", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), stone().farShare(Losses), L"no other side", LINE_INFO());
        }

        TEST_METHOD(withoutASubstanceNothingConducts)
        {
            Assert::IsFalse(HeatConduction().conducts(), L"by default", LINE_INFO());
            Assert::IsTrue(stone().conducts() && steel().conducts(), L"these do", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), HeatConduction().diffusivity(), L"no capacity", LINE_INFO());
        }
    };
}
