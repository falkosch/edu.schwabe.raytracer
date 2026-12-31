#include "raytracing_tests.h"

#include <raytracing/shading/water/WaveSpectrum.h>

#include <cmath>
#include <limits>
#include <numbers>

namespace raytracer::test
{
    TEST_CLASS(WaveSpectrumTest)
    {
        static constexpr auto Sea = std::numeric_limits<Float_64>::infinity();

        // The spectrum times a power of the wave number, summed up over all waves
        static Float_64 momentOf(const WaveSpectrum& spectrum, const int power)
        {
            constexpr auto Step = 0.002;
            auto sum = 0.0;
            for (auto logarithm = std::log(1e-4); logarithm < std::log(1e4); logarithm += Step)
            {
                const auto number = std::exp(logarithm);
                sum += spectrum.heights(number) * std::pow(number, power + 1) * Step;
            }
            return sum;
        }

        static Float_64 significantHeight(const WaveSpectrum& spectrum)
        {
            return 4.0 * std::sqrt(momentOf(spectrum, 0));
        }

    public:
        // A grown up sea under 10 m/s: waves of 2.5 m, the highest ones some 90 m long
        TEST_METHOD(theOpenSea)
        {
            const auto sea = WaveSpectrum(10.0, Sea);
            Assert::AreEqual(2.5, significantHeight(sea), 0.35, L"their height", LINE_INFO());
            Assert::AreEqual(90.0, 2.0 * std::numbers::pi / sea.peak(), 5.0, L"their length", LINE_INFO());
            // it grows with the wind's square
            Assert::AreEqual(4.0, significantHeight(WaveSpectrum(20.0, Sea)) / significantHeight(sea), 0.2,
                             L"twice the wind", LINE_INFO());
        }

        // The slopes that Cox and Munk 1954 found by the sun's glitter: their mean square 0.003 + 0.00512 per m/s
        TEST_METHOD(theSlopesAreCoxAndMunks)
        {
            for (const auto wind : {4.0, 7.0, 10.0, 14.0})
            {
                const auto expected = 0.003 + 0.00512 * wind;
                Assert::AreEqual(
                    expected, momentOf(WaveSpectrum(wind, Sea), 2), 0.25 * expected, L"mean square slope", LINE_INFO()
                );
            }
        }

        // 10 km behind a coast they are shorter and lower: as the JONSWAP measurements have it (Hasselmann et al. 1973:
        // 0.51 m and 0.35 waves per second there)
        TEST_METHOD(theyGrowWithTheWay)
        {
            const auto lake = WaveSpectrum(10.0, 1e4);
            Assert::AreEqual(0.51, significantHeight(lake), 0.1, L"their height", LINE_INFO());
            const auto perSecond = WaveSpectrum::frequency(lake.peak()) / (2.0 * std::numbers::pi);
            Assert::AreEqual(0.35, perSecond, 0.04, L"their pace", LINE_INFO());
            auto before = 0.0;
            for (const auto fetch : {1.0, 10.0, 100.0, 1e3, 1e4, 1e5, 1e6})
            {
                const auto height = significantHeight(WaveSpectrum(6.0, fetch));
                Assert::IsTrue(height > before, L"higher", LINE_INFO());
                before = height;
            }
            Assert::AreEqual(significantHeight(WaveSpectrum(6.0, Sea)), before, 0.05, L"as high as the sea's",
                             LINE_INFO());
        }

        TEST_METHOD(withoutWindThereAreNone)
        {
            for (const auto& still : {WaveSpectrum(0.0, Sea), WaveSpectrum(5.0, 0.0), WaveSpectrum(-1.0, 100.0)})
            {
                Assert::AreEqual(0.0, still.heights(1.0), L"flat", LINE_INFO());
                Assert::AreEqual(0.0, still.alongWind(1.0), L"no direction", LINE_INFO());
            }
        }

        // The long waves run with the wind, the shorter ones all about, the ripples with it again
        TEST_METHOD(theLongOnesRunWithTheWind)
        {
            const auto sea = WaveSpectrum(10.0, Sea);
            Assert::IsTrue(sea.alongWind(sea.peak()) > 0.99, L"the longest", LINE_INFO());
            const auto between = sea.alongWind(20.0);
            Assert::IsTrue(between < 0.3 && between > 0.1, L"between", LINE_INFO());
            Assert::IsTrue(sea.alongWind(370.0) > between + 0.1, L"ripples", LINE_INFO());
        }
    };
}
