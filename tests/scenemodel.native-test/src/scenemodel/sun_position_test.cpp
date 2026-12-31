#include "scenemodel_tests.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace scenemodel::test
{
    TEST_CLASS(SunPositionTest)
    {
        static constexpr auto EarthsTilt = 23.44;

        [[nodiscard]] static SunPosition
        at(const double latitude, const double day, const double time, const double tilt = EarthsTilt)
        {
            return sunPosition(
                static_cast<Float>(latitude), static_cast<Float>(day), static_cast<Float>(time),
                static_cast<Float>(tilt)
            );
        }

        // The sun's highest elevation over the day, minute by minute
        [[nodiscard]] static Float highest(const double latitude, const double day, const double tilt = EarthsTilt)
        {
            auto best = static_cast<Float>(-90);
            for (auto minute = 0; minute < 24 * 60; ++minute)
            {
                best = std::max(best, at(latitude, day, minute / 60.0, tilt).elevation);
            }
            return best;
        }

        // An azimuth's difference from another, within [-180, 180)
        [[nodiscard]] static Float apart(const Float azimuth, const double other)
        {
            const auto difference = static_cast<double>(azimuth) - other;
            return static_cast<Float>(difference - 360.0 * std::floor((difference + 180.0) / 360.0));
        }

    public:
        // The Earth is nearest on January 4 and farthest on July 5: 0.98329 and 1.01671 of the mean distance
        TEST_METHOD(theSunComesNearerAndGoesFartherOverTheYear)
        {
            constexpr auto Tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(static_cast<Float>(0.98329), at(0, 4, 12).distance, Tolerance, L"nearest", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.01671), at(0, 186, 12).distance, Tolerance, L"farthest", LINE_INFO());
            auto circle = OrbitModel::earths();
            circle.eccentricity = Zero<Float>();
            const auto round = sunPosition(
                Zero<Float>(), static_cast<Float>(4), static_cast<Float>(12), static_cast<Float>(EarthsTilt), circle
            );
            Assert::AreEqual(One<Float>(), round.distance, L"always as far", LINE_INFO());
        }

        // Another planet's year: its solstice comes after as much of it, and its sun runs ahead by its own ellipse
        TEST_METHOD(aPlanetHasAYearOfItsOwn)
        {
            constexpr auto Year = 700.0;
            const auto tilt = static_cast<Float>(EarthsTilt);
            const auto noon = static_cast<Float>(12);
            const auto north = static_cast<Float>(60);
            auto year = OrbitModel::earths();
            year.eccentricity = Zero<Float>();
            year.period = static_cast<Float>(Year);
            // the sun's longitude of 90 degrees (noon is half a day after the day begins)
            const auto solstice = static_cast<Float>(1.0 + (450.0 - 279.96718) / 360.0 * Year - 0.5);
            Assert::AreEqual(
                static_cast<Float>(30.0 + EarthsTilt), sunPosition(north, solstice, noon, tilt, year).elevation,
                static_cast<Float>(1e-3), L"the summer solstice", LINE_INFO()
            );
            // a year later it is there again
            const auto now = sunPosition(north, static_cast<Float>(100), noon, tilt, year);
            const auto then = sunPosition(north, static_cast<Float>(100.0 + Year), noon, tilt, year);
            Assert::AreEqual(now.elevation, then.elevation, static_cast<Float>(1e-3), L"the next year", LINE_INFO());
            // a quarter of a long ellipse after the nearest place the true sun is far ahead: at the mean sun's noon it
            // is still in the east
            year.start = Zero<Float>();
            year.nearest = Zero<Float>();
            year.eccentricity = static_cast<Float>(0.3);
            const auto ahead = sunPosition(
                Zero<Float>(), static_cast<Float>(0.5 + Year / 4.0), noon, Zero<Float>(), year
            );
            Assert::AreEqual(static_cast<Float>(90), ahead.azimuth, static_cast<Float>(1e-3), L"in the east",
                             LINE_INFO());
            Assert::IsTrue(ahead.elevation < static_cast<Float>(65), L"before it culminates", LINE_INFO());
        }

        TEST_METHOD(theEarthsSunMatchesTheAstronomicalAlmanac)
        {
            // the Almanac's low-precision formula (its series for the orbit, accurate to 0.01 degrees), computed apart:
            // latitude, day, time, elevation, azimuth
            constexpr std::array<std::array<double, 5>, 8> References{{
                {48.0, 172.0, 10.0, 55.5997, 124.7402},
                {48.0, 355.0, 12.0, 18.5638, 180.5376},
                {-33.9, 15.0, 16.5, 31.7553, 264.5156},
                {0.0, 80.0, 12.0, 88.1512, 87.6692},
                {64.1, 300.0, 14.25, 8.0203, 217.1148},
                {35.0, 42.0, 7.75, 9.5255, 114.9220},
                {-60.0, 200.0, 11.0, 7.9528, 15.5928},
                {20.0, 307.0, 18.0, -8.8338, 257.1514},
            }};
            for (const auto& [latitude, day, time, elevation, azimuth] : References)
            {
                const auto position = at(latitude, day, time);
                const auto tolerance = static_cast<Float>(0.02);
                Assert::AreEqual(
                    static_cast<Float>(elevation), position.elevation, tolerance, L"elevation", LINE_INFO()
                );
                Assert::AreEqual(Zero<Float>(), apart(position.azimuth, azimuth), tolerance, L"azimuth", LINE_INFO());
            }
        }

        TEST_METHOD(noonWandersByTheEquationOfTime)
        {
            // the sun is due south at 12:14:13 on February 11 and at 11:43:35 on November 3, not at 12:00
            Assert::AreEqual(
                Zero<Float>(), apart(at(45.0, 42.0, 12.0 + 14.0 / 60.0 + 13.0 / 3600.0).azimuth, 180.0),
                static_cast<Float>(0.2), L"February", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), apart(at(45.0, 307.0, 11.0 + 43.0 / 60.0 + 35.0 / 3600.0).azimuth, 180.0),
                static_cast<Float>(0.2), L"November", LINE_INFO()
            );
            Assert::IsTrue(apart(at(45.0, 42.0, 12.0).azimuth, 180.0) < -One<Float>(), L"not yet south", LINE_INFO());
            // south of the sun's path it culminates in the north
            Assert::AreEqual(
                Zero<Float>(), apart(at(-34.0, 15.0, 12.0 + 9.3 / 60.0).azimuth, 0.0), static_cast<Float>(0.5),
                L"in the north", LINE_INFO()
            );
        }

        TEST_METHOD(theTiltMakesTheSeasons)
        {
            // the noon sun at 45 degrees north: 90 - 45 plus or minus the tilt at the solstices, 45 without a tilt
            const auto tolerance = static_cast<Float>(0.05);
            Assert::AreEqual(
                static_cast<Float>(45.0 + EarthsTilt), highest(45.0, 172.0), tolerance, L"summer", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(45.0 - EarthsTilt), highest(45.0, 355.0), tolerance, L"winter", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(45), highest(45.0, 172.0, 0.0), tolerance, L"no summer", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(45), highest(45.0, 355.0, 0.0), tolerance, L"no winter", LINE_INFO());
            // the polar night and day
            Assert::IsTrue(highest(80.0, 355.0) < Zero<Float>(), L"polar night", LINE_INFO());
            Assert::IsTrue(at(80.0, 172.0, 0.0).elevation > Zero<Float>(), L"midnight sun", LINE_INFO());
            // a planet on its side: its pole under the sun at the solstice
            Assert::IsTrue(at(90.0, 172.0, 0.0, 90.0).elevation > static_cast<Float>(88), L"overhead", LINE_INFO());
        }

        TEST_METHOD(theSunRisesInTheEastAlsoWhereThePlanetTurnsAgainstItsOrbit)
        {
            for (const auto tilt : {EarthsTilt, 177.0})
            {
                const auto morning = at(45.0, 172.0, 6.0, tilt);
                const auto evening = at(45.0, 172.0, 18.0, tilt);
                Assert::IsTrue(
                    morning.azimuth > static_cast<Float>(45) && morning.azimuth < static_cast<Float>(135), L"east",
                    LINE_INFO()
                );
                Assert::IsTrue(
                    evening.azimuth > static_cast<Float>(225) && evening.azimuth < static_cast<Float>(315), L"west",
                    LINE_INFO()
                );
                Assert::IsTrue(
                    at(45.0, 172.0, 12.0, tilt).elevation > morning.elevation, L"higher at noon", LINE_INFO()
                );
            }
        }
    };
}
