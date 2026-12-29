#include "scenemodel_tests.h"

#include <cmath>
#include <numbers>

namespace scenemodel::test
{
    TEST_CLASS(TrueAnomalyTest)
    {
    public:
        // Forwards by Kepler's equation from places all around orbits from a circle to nearly a line
        TEST_METHOD(itSolvesKeplersEquation)
        {
            for (const auto eccentricity : {0.0, 0.0167, 0.3, 0.8, 0.99, 0.999999})
            {
                for (auto step = -179; step < 180; ++step)
                {
                    const auto eccentric = step * std::numbers::pi / 180.0;
                    const auto mean = eccentric - eccentricity * std::sin(eccentric);
                    const auto anomaly = trueAnomaly(mean, eccentricity);
                    // how far away it is then, both ways
                    const auto distance = 1.0 - eccentricity * std::cos(eccentric);
                    Assert::AreEqual(std::cos(eccentric) - eccentricity, distance * std::cos(anomaly), 1e-7, L"along",
                                     LINE_INFO());
                    Assert::AreEqual(
                        std::sqrt(1.0 - eccentricity * eccentricity) * std::sin(eccentric),
                        distance * std::sin(anomaly), 1e-7, L"across", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(itRepeatsAfterATurn)
        {
            constexpr auto Turn = 2.0 * std::numbers::pi;
            Assert::AreEqual(trueAnomaly(1.0, 0.4), trueAnomaly(1.0 + 3.0 * Turn, 0.4), 1e-12, L"later", LINE_INFO());
            Assert::AreEqual(trueAnomaly(1.0, 0.4), trueAnomaly(1.0 - 2.0 * Turn, 0.4), 1e-12, L"before", LINE_INFO());
            Assert::AreEqual(0.0, trueAnomaly(0.0, 0.999), 1e-12, L"the nearest point", LINE_INFO());
        }
    };
}
