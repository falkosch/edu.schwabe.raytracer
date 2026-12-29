#include "scenemodel_tests.h"

#include <array>
#include <cmath>
#include <numbers>

namespace scenemodel::test
{
    TEST_CLASS(StarOrientationTest)
    {
        static constexpr auto PerDegree = std::numbers::pi / 180.0;

        // Where a star of the right ascension and declination (degrees) stands in the scene, by the textbook's hour
        // angle, elevation and azimuth from north towards east
        [[nodiscard]] static Float4
        placeOf(const BackgroundModel& background, const double rightAscension, const double declination)
        {
            const auto latitude = static_cast<double>(background.latitude) * PerDegree;
            const auto hourAngle =
                (static_cast<double>(siderealTime(background.day, background.time, background.axialTilt))
                 - rightAscension)
                * PerDegree;
            const auto height = std::sin(latitude) * std::sin(declination * PerDegree)
                + std::cos(latitude) * std::cos(declination * PerDegree) * std::cos(hourAngle);
            const auto towardsNorth = std::sin(declination * PerDegree) * std::cos(latitude)
                - std::cos(declination * PerDegree) * std::cos(hourAngle) * std::sin(latitude);
            const auto towardsEast = -std::cos(declination * PerDegree) * std::sin(hourAngle);
            const auto north = static_cast<double>(background.north) * PerDegree;
            return Float4(
                static_cast<Float>(towardsNorth * std::sin(north) + towardsEast * std::cos(north)),
                static_cast<Float>(height),
                static_cast<Float>(-towardsNorth * std::cos(north) + towardsEast * std::sin(north)), Zero<Float>()
            );
        }

        static void assertClose(const Float4& expected, const Float4& actual, const wchar_t* const name)
        {
            Assert::IsTrue(length3(expected - actual) < static_cast<Float>(2e-3), name, LINE_INFO());
        }

    public:
        // The galaxy's middle and its north pole (J2000: 17h45m37s -28.936, 12h51m26s +27.128) by their coordinates, at
        // several places and times
        TEST_METHOD(theGalaxyLiesWhereTheMilkyWayDoes)
        {
            constexpr std::array<std::array<double, 4>, 5> Places{{
                {48.0, 172.0, 0.0, 0.0},
                {-29.0, 172.0, 23.5, 90.0},
                {0.0, 10.0, 4.0, -30.0},
                {90.0, 300.0, 18.0, 200.0},
                {-75.0, 80.0, 12.0, 45.0},
            }};
            for (const auto& [latitude, day, time, north] : Places)
            {
                BackgroundModel background;
                background.latitude = static_cast<Float>(latitude);
                background.day = static_cast<Float>(day);
                background.time = static_cast<Float>(time);
                background.north = static_cast<Float>(north);
                const auto orientation = starOrientation(background, StarsModel{});
                assertClose(placeOf(background, 266.405, -28.936), orientation * OneX<Float4>(), L"its middle");
                assertClose(placeOf(background, 192.859, 27.128), orientation * OneY<Float4>(), L"its pole");
                // a rotation, not a mirror image: Deneb's place in the plane, at the longitude 90 (21h12m, +48.33)
                assertClose(placeOf(background, 318.004, 48.330), orientation * -OneZ<Float4>(), L"longitude 90");
            }
        }

        // The middle of the Milky Way stands highest where it culminates, over the south
        TEST_METHOD(theStarsRiseFourMinutesEarlierEveryDay)
        {
            const auto axialTilt = BackgroundModel{}.axialTilt;
            const auto at = [&](const double day, const double time)
            {
                return siderealTime(static_cast<Float>(day), static_cast<Float>(time), axialTilt);
            };
            const auto tolerance = static_cast<Float>(0.5);
            // Greenwich's at the noon of January 1, 2000: 18h41m50s
            Assert::AreEqual(static_cast<Float>(280.46), at(1.0, 12.0), tolerance, L"new year's noon", LINE_INFO());
            // the September equinox: the sun at 12 h, so 0 h culminates at midnight
            const auto equinox = at(266.0, 0.0);
            Assert::IsTrue(equinox < Two<Float>() || equinox > static_cast<Float>(358), L"equinox", LINE_INFO());
            const auto minutes = (at(101.0, 22.0) - at(100.0, 22.0)) * static_cast<Float>(4);
            Assert::AreEqual(static_cast<Float>(3.94), minutes, static_cast<Float>(0.02), L"a day later", LINE_INFO());
            const auto hour = at(100.0, 23.0) - at(100.0, 22.0);
            Assert::AreEqual(static_cast<Float>(15.041), hour, static_cast<Float>(0.005), L"an hour later",
                             LINE_INFO());
        }

        TEST_METHOD(theStarsTurnAboutThePole)
        {
            // the celestial pole stands as high as the latitude, over the north, at any time
            BackgroundModel background;
            background.latitude = static_cast<Float>(35);
            const auto poleAt = [&](const double time)
            {
                background.time = static_cast<Float>(time);
                // the direction of the pole in the galaxy's frame: longitude 122.932, latitude 27.128
                const auto longitude = 122.932 * PerDegree;
                const auto latitude = 27.128 * PerDegree;
                const auto pole = Float4(
                    static_cast<Float>(std::cos(latitude) * std::cos(longitude)),
                    static_cast<Float>(std::sin(latitude)),
                    static_cast<Float>(-std::cos(latitude) * std::sin(longitude)), Zero<Float>()
                );
                return starOrientation(background, StarsModel{}) * pole;
            };
            const auto expected = Float4(
                Zero<Float>(), static_cast<Float>(std::sin(35.0 * PerDegree)),
                static_cast<Float>(-std::cos(35.0 * PerDegree)), Zero<Float>()
            );
            assertClose(expected, poleAt(1.0), L"at night");
            assertClose(expected, poleAt(9.0), L"8 hours later");
        }

        TEST_METHOD(theBandLiesWhereItIsPut)
        {
            // over the equator without a tilt: its pole is the planet's
            BackgroundModel background;
            background.latitude = static_cast<Float>(90);
            StarsModel stars;
            stars.galaxyTilt = Zero<Float>();
            assertClose(OneY<Float4>(), starOrientation(background, stars) * OneY<Float4>(), L"overhead");
            // its middle at the right ascension of the crossing and the angle from there
            stars.galaxyNode = static_cast<Float>(30);
            stars.galaxyCenter = static_cast<Float>(50);
            assertClose(placeOf(background, 80.0, 0.0), starOrientation(background, stars) * OneX<Float4>(), L"middle");
        }
    };
}
