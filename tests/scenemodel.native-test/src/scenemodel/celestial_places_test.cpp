#include "scenemodel_tests.h"

#include <array>
#include <cmath>
#include <utility>

namespace scenemodel::test
{
    TEST_CLASS(CelestialPlacesTest)
    {
        // A moon that hardly moves over a year, so far away that the ground is as good as the planet's middle
        [[nodiscard]] static CelestialBodyModel slowMoon(const double start)
        {
            CelestialBodyModel body;
            body.orbit = OrbitModel{
                static_cast<Float>(2e6), static_cast<Float>(1e9), Zero<Float>(), Zero<Float>(),
                static_cast<Float>(start), Zero<Float>(), Zero<Float>()
            };
            return body;
        }

        [[nodiscard]] static Float degreesBetween(const Float4& a, const Float4& b)
        {
            const auto cosine = clamp(dot3(normalize3(a), normalize3(b)), NegativeOne<Float>(), One<Float>());
            return std::acos(cosine) * static_cast<Float>(180) * ReciprocalPi<Float>();
        }

    public:
        // The planet's orbital plane is where the sun passes: along it from the vernal equinox by 0, 90, 180 and 270
        // degrees at the equinoxes and solstices (of a common year, at noon: within a degree), whatever the tilt
        TEST_METHOD(theSunRunsAlongThePlaneOfTheOrbits)
        {
            constexpr std::array<std::pair<double, double>, 4> Seasons{
                {{79.5, 0}, {172.2, 90}, {265.8, 180}, {355.6, 270}}
            };
            for (const auto tilt : {23.44, 60.0})
            {
                for (const auto& [day, longitude] : Seasons)
                {
                    BackgroundModel background;
                    background.axialTilt = static_cast<Float>(tilt);
                    background.day = static_cast<Float>(day);
                    background.time = static_cast<Float>(12);
                    background.latitude = static_cast<Float>(48);
                    background.north = static_cast<Float>(30);
                    background.bodies.push_back(slowMoon(longitude));
                    const auto places = celestialPlaces(background);
                    Assert::IsTrue(
                        degreesBetween(places.suns[0].direction, places.bodies[0].place.direction) < One<Float>(),
                        L"beside the sun", LINE_INFO()
                    );
                    Assert::IsTrue(places.bodies[0].lit < static_cast<Float>(1e-3), L"new", LINE_INFO());
                }
            }
        }

        // Once round it goes through its phases, and back to where it was against the stars after its period
        TEST_METHOD(aMoonGoesThroughItsPhases)
        {
            BackgroundModel background;
            background.day = static_cast<Float>(80);
            background.time = static_cast<Float>(12);
            for (const auto start : {0.0, 60.0, 90.0, 180.0})
            {
                background.bodies = {slowMoon(start)};
                const auto lit = celestialPlaces(background).bodies[0].lit;
                const auto expected = Half<double>() * (1.0 - std::cos(start * 0.0174532925));
                Assert::AreEqual(static_cast<Float>(expected), lit, static_cast<Float>(0.02), L"its phase",
                                 LINE_INFO());
            }
            // what stands behind the sun is full
            background.bodies = {slowMoon(0.0)};
            background.bodies[0].orbit.distance = static_cast<Float>(1e9);
            Assert::IsTrue(celestialPlaces(background).bodies[0].lit > static_cast<Float>(0.99), L"full", LINE_INFO());

            CelestialBodyModel moon;
            moon.orbit.period = static_cast<Float>(10);
            background.bodies = {moon};
            const auto before = celestialPlaces(background).bodies[0];
            const auto frameBefore = transpose(equatorialFrame(background));
            background.day += static_cast<Float>(10);
            const auto after = celestialPlaces(background).bodies[0];
            const auto frameAfter = transpose(equatorialFrame(background));
            // (declinations and right ascensions, seen from the middle, not the ground)
            const auto inStars = [](const MFloat4x4& frame, const CelestialBodyPlace& place)
            {
                const auto vector = place.place.direction * Float4(place.place.distance)
                    + OneY<Float4>() * Float4(static_cast<Float>(6371));
                return Float4(dot3(frame.row0, vector), dot3(frame.row1, vector), dot3(frame.row2, vector),
                              Zero<Float>());
            };
            Assert::IsTrue(
                degreesBetween(inStars(frameBefore, before), inStars(frameAfter, after)) < static_cast<Float>(0.1),
                L"back again", LINE_INFO()
            );
        }

        // The Moon is as large as the Sun, and as far as its orbit puts it, less where it stands overhead
        TEST_METHOD(aMoonIsAsLargeAsItsDistanceMakesIt)
        {
            BackgroundModel background;
            background.bodies.emplace_back().orbit.eccentricity = Zero<Float>();
            for (const auto time : {0.0, 6.0, 12.0, 18.0})
            {
                background.time = static_cast<Float>(time);
                const auto places = celestialPlaces(background);
                const auto& moon = places.bodies[0].place;
                Assert::AreEqual(
                    static_cast<Float>(384400) - static_cast<Float>(6371) * y(moon.direction), moon.distance,
                    static_cast<Float>(120), L"its distance", LINE_INFO()
                );
                Assert::AreEqual(static_cast<Float>(0.259), moon.angularRadius, static_cast<Float>(0.006), L"its size",
                                 LINE_INFO());
                // (in June, when the Earth is 1.6 % farther away than on average)
                Assert::AreEqual(static_cast<Float>(0.2622), places.suns[0].angularRadius, static_cast<Float>(2e-4),
                                 L"the Sun's", LINE_INFO());
                const auto position = sunPosition(background.latitude, background.day, background.time,
                                                  background.axialTilt);
                Assert::AreEqual(position.elevation, places.suns[0].elevation, L"where it stands", LINE_INFO());
                Assert::AreEqual(position.azimuth, places.suns[0].azimuth, L"its bearing", LINE_INFO());
            }
        }

        // What circles the sun inside the planet's orbit stays near it; a further sun circles the first at its distance
        TEST_METHOD(whatCirclesTheSunStandsAboutIt)
        {
            BackgroundModel background;
            CelestialBodyModel venus;
            venus.around = OrbitCenter::Sun;
            venus.orbit = OrbitModel{
                static_cast<Float>(1.0821e8), static_cast<Float>(224.7), static_cast<Float>(3.39),
                static_cast<Float>(76.7), Zero<Float>(), Zero<Float>(), Zero<Float>()
            };
            background.bodies.push_back(venus);
            SunModel dwarf;
            dwarf.orbit.distance = static_cast<Float>(3e7);
            dwarf.orbit.period = static_cast<Float>(40);
            background.suns.push_back(dwarf);
            auto farthest = Zero<Float>();
            for (auto day = 1; day < 366; day += 7)
            {
                background.day = static_cast<Float>(day);
                const auto places = celestialPlaces(background);
                const auto& sun = places.suns[0];
                farthest = max(farthest, degreesBetween(sun.direction, places.bodies[0].place.direction));
                // (up to asin(3e7 / 1.471e8))
                Assert::IsTrue(degreesBetween(sun.direction, places.suns[1].direction) < static_cast<Float>(11.8),
                               L"the second sun", LINE_INFO());
                const auto between = length3(
                    sun.direction * Float4(sun.distance) - places.suns[1].direction * Float4(places.suns[1].distance)
                );
                Assert::AreEqual(static_cast<Float>(3e7), between, static_cast<Float>(3e4), L"its orbit", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(1.0821e8), w(places.bodies[0].toSuns[0]), static_cast<Float>(1e5),
                                 L"the planet's from its sun", LINE_INFO());
            }
            Assert::IsTrue(farthest > static_cast<Float>(44) && farthest < static_cast<Float>(47),
                           L"Venus's greatest elongation", LINE_INFO());
        }

        // An ellipse: nearest and farthest by the eccentricity, half a period apart, and ahead of an even pace between
        // them; it shows more of one side then
        TEST_METHOD(anEllipseComesNearAndGoesFar)
        {
            BackgroundModel background;
            background.bodies.push_back(slowMoon(0));
            auto& orbit = background.bodies[0].orbit;
            orbit.eccentricity = static_cast<Float>(0.2);
            orbit.nearest = static_cast<Float>(40);
            const auto at = [&](const double start)
            {
                orbit.start = static_cast<Float>(start);
                return celestialPlaces(background).bodies[0];
            };
            const auto distance = [&](const double start) { return length3(at(start).fromPlanet); };
            Assert::AreEqual(static_cast<Float>(1.6e6), distance(40), static_cast<Float>(20), L"nearest", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.4e6), distance(220), static_cast<Float>(20), L"farthest",
                             LINE_INFO());
            // a quarter of its period after the nearest place: by Kepler's equation 112.34 degrees on (E = 101.24)
            const auto quarter = at(130);
            Assert::AreEqual(static_cast<Float>(112.34), degreesBetween(at(40).fromPlanet, quarter.fromPlanet),
                             static_cast<Float>(0.05), L"fast there", LINE_INFO());
            const auto front = transpose(quarter.axes).row0;
            const auto even = degreesBetween(front, -quarter.fromPlanet);
            Assert::AreEqual(static_cast<Float>(22.34), even, static_cast<Float>(0.1), L"libration", LINE_INFO());
        }

        // The planet's shadow, 1.4 degrees wide at the Moon: over all of it, half of it, none, and none at new moon
        TEST_METHOD(aMoonInThePlanetsShadow)
        {
            BackgroundModel background;
            background.bodies.emplace_back();
            auto& orbit = background.bodies[0].orbit;
            orbit = slowMoon(0).orbit;
            orbit.distance = static_cast<Float>(384400);
            const auto sun = celestialPlaces(background).suns[0];
            const auto angle = [&](const double start)
            {
                orbit.start = static_cast<Float>(start);
                return degreesBetween(celestialPlaces(background).bodies[0].fromPlanet, -sun.direction);
            };
            auto full = 0.0;
            for (auto start = 0.0; start < 360.0; start += 0.05)
            {
                full = angle(start) < angle(full) ? start : full;
            }
            const auto inShadow = [&](const double start)
            {
                orbit.start = static_cast<Float>(start);
                return celestialPlaces(background).bodies[0].inShadow;
            };
            Assert::AreEqual(One<Float>(), inShadow(full), static_cast<Float>(1e-5), L"all of it", LINE_INFO());
            Assert::AreEqual(Half<Float>(), inShadow(full + 0.95), static_cast<Float>(0.15), L"half of it",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), inShadow(full + 1.4), L"beside it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), inShadow(full + 180), L"new", LINE_INFO());
        }

        // The body's axes: at right angles, the pole tilted against the orbit's, the same side to the planet or a turn
        // by its own period
        TEST_METHOD(aBodyTurnsAboutItsTiltedPole)
        {
            BackgroundModel background;
            background.latitude = static_cast<Float>(20);
            background.bodies.emplace_back().orbit.eccentricity = Zero<Float>();
            background.bodies.back().rotationPeriod = Zero<Float>();
            for (const auto day : {3.0, 9.0, 17.0})
            {
                background.day = static_cast<Float>(day);
                background.bodies[0].axialTilt = Zero<Float>();
                const auto place = celestialPlaces(background).bodies[0];
                const auto axes = transpose(place.axes);
                Assert::AreEqual(One<Float>(), length3(axes.row0), static_cast<Float>(1e-5), L"unit", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), dot3(axes.row0, axes.row1), static_cast<Float>(1e-5),
                                 L"at right angles", LINE_INFO());
                Assert::IsTrue(length3(cross3(axes.row0, axes.row1) - axes.row2) < static_cast<Float>(1e-5),
                               L"right-handed", LINE_INFO());
                Assert::IsTrue(degreesBetween(axes.row0, -place.place.direction) < static_cast<Float>(1.1),
                               L"its face", LINE_INFO());

                background.bodies[0].axialTilt = static_cast<Float>(26.7);
                const auto tilted = transpose(celestialPlaces(background).bodies[0].axes);
                Assert::AreEqual(static_cast<Float>(26.7), degreesBetween(axes.row1, tilted.row1),
                                 static_cast<Float>(0.02), L"its tilt", LINE_INFO());
            }
            // a quarter of a turn
            background.bodies[0].axialTilt = Zero<Float>();
            background.bodies[0].rotationPeriod = static_cast<Float>(4);
            background.time = static_cast<Float>(6);
            const auto frontOf = [&]
            {
                const auto frame = transpose(equatorialFrame(background));
                const auto front = transpose(celestialPlaces(background).bodies[0].axes).row0;
                return Float4(dot3(frame.row0, front), dot3(frame.row1, front), dot3(frame.row2, front), Zero<Float>());
            };
            const auto before = frontOf();
            background.day += One<Float>();
            Assert::AreEqual(static_cast<Float>(90), degreesBetween(before, frontOf()), static_cast<Float>(0.05),
                             L"its day", LINE_INFO());
        }
    };
}
