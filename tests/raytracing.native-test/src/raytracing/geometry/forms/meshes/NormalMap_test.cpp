#include "raytracing_tests.h"

#include <cmath>
#include <limits>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        const auto Tolerance = static_cast<Float>(1e-5);

        // A map of one texel of the red, green and blue
        NormalMap ofTexel(const int red, const int green, const int blue, const double strength = 1)
        {
            return NormalMap(
                1, 1,
                {static_cast<unsigned char>(blue), static_cast<unsigned char>(green),
                 static_cast<unsigned char>(red), static_cast<unsigned char>(255)},
                static_cast<Float>(strength)
            );
        }

        Float4 direction(const double x, const double y, const double z)
        {
            return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>());
        }

        void assertDirection(
            const Float4& actual, const double ex, const double ey, const double ez, const wchar_t* const what,
            const double tolerance = 1e-5
        )
        {
            Assert::AreEqual(static_cast<Float>(ex), x(actual), static_cast<Float>(tolerance), what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(ey), y(actual), static_cast<Float>(tolerance), what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(ez), z(actual), static_cast<Float>(tolerance), what, LINE_INFO());
        }

        // The tangent of a corner with the normal where u and v grow in the directions (of any length), its side in w
        Float4 tangentOf(const Float4& normal, const Float4& alongU, const Float4& alongV)
        {
            const auto tangent = normalize3(alongU - normal * dot3v(normal, alongU));
            return replaceW(
                tangent, dot3(cross3(normal, tangent), alongV) < Zero<Float>() ? NegativeOne<Float>() : One<Float>()
            );
        }

        // The normal bent by the map's texel at the texture coordinates 0
        Float4 bendWith(
            const NormalMap& map, const Float4& normal, const Float4& flatNormal, const Float4& alongU,
            const Float4& alongV
        )
        {
            return NormalMap::bend(map.sample(Zero<Float4>()), normal, flatNormal, tangentOf(normal, alongU, alongV));
        }

        // The normal of a facet in the xy plane, u along x and v along y, bent by the map
        Float4 bendOnXY(const NormalMap& map)
        {
            return bendWith(map, OneZ<Float4>(), OneZ<Float4>(), direction(2, 0, 0), direction(0, 3, 0));
        }

        const auto Diagonal = std::sqrt(0.5);
    }

    TEST_CLASS(NormalMapTest)
    {
    public:
        TEST_METHOD(sampleDecodesTheBytesToMinusOneToOne)
        {
            assertDirection(ofTexel(255, 0, 255).sample(Zero<Float4>()), 1, -1, 1, L"the ends of the range");
            assertDirection(ofTexel(0, 255, 0).sample(Zero<Float4>()), -1, 1, -1, L"the other ends");
            const auto flat = ofTexel(128, 128, 255).sample(Zero<Float4>());
            assertDirection(flat, 1.0 / 255.0, 1.0 / 255.0, 1, L"128: a 255th above 0");
            Assert::AreEqual(Zero<Float>(), w(flat), L"w 0", LINE_INFO());
        }

        TEST_METHOD(sampleScalesXAndYByTheStrength)
        {
            assertDirection(ofTexel(255, 0, 255, 0.5).sample(Zero<Float4>()), 0.5, -0.5, 1, L"half as tilted");
            assertDirection(ofTexel(255, 0, 0, 2).sample(Zero<Float4>()), 2, -2, -1, L"twice, z as it is");
            assertDirection(ofTexel(255, 0, 255, 0).sample(Zero<Float4>()), 0, 0, 1, L"not at all");
            Assert::AreEqual(Zero<Float>(), w(ofTexel(255, 0, 255, 0.5).sample(Zero<Float4>())), L"w 0", LINE_INFO());
        }

        TEST_METHOD(sampleReadsBetweenTheTexelsAroundThePoint)
        {
            // two texels side by side: red 0 and 255; two rows: green 0 at the bottom, 255 at the top
            const NormalMap columns(2, 1, {255, 128, 0, 255, 255, 128, 255, 255}, One<Float>());
            const auto u = [](const double value)
            {
                return Float4(static_cast<Float>(value), Half<Float>(), Zero<Float>(), Zero<Float>());
            };
            assertDirection(columns.sample(u(0.25)), -1, 1.0 / 255.0, 1, L"the left texel");
            assertDirection(columns.sample(u(0.75)), 1, 1.0 / 255.0, 1, L"the right texel");
            assertDirection(columns.sample(u(0.5)), 0, 1.0 / 255.0, 1, L"between them");
            assertDirection(columns.sample(u(0.625)), 0.5, 1.0 / 255.0, 1, L"three quarters of the right one");
            assertDirection(columns.sample(u(1.25)), -1, 1.0 / 255.0, 1, L"repeated");

            const NormalMap rows(1, 2, {255, 0, 128, 255, 255, 255, 128, 255}, One<Float>());
            const auto v = [](const double value)
            {
                return Float4(Half<Float>(), static_cast<Float>(value), Zero<Float>(), Zero<Float>());
            };
            assertDirection(rows.sample(v(0.25)), 1.0 / 255.0, -1, 1, L"the bottom row is the first");
            assertDirection(rows.sample(v(0.75)), 1.0 / 255.0, 1, 1, L"the top row");
        }

        TEST_METHOD(aFlatMapLeavesTheNormalWithinRounding)
        {
            // 128 is a 255th above 0: the normal tilts by a quarter of a degree
            assertDirection(bendOnXY(ofTexel(128, 128, 255)), 0, 0, 1, L"as it was", 0.005);
            // a smooth normal off the facet's
            const auto normal = normalize3(direction(0.3, -0.2, 1));
            const auto bent = bendWith(
                ofTexel(128, 128, 255), normal, OneZ<Float4>(), direction(1, 0, 0), direction(0, 1, 0)
            );
            assertDirection(bent, x(normal), y(normal), z(normal), L"the smooth normal as it was", 0.006);
            Assert::AreEqual(One<Float>(), length3(bent), Tolerance, L"of length 1", LINE_INFO());
        }

        TEST_METHOD(aTiltedTexelBendsTowardsTheDirectionsOfUAndV)
        {
            // red: along u (as far as out of the surface: 45 degrees)
            assertDirection(bendOnXY(ofTexel(255, 128, 255)), Diagonal, 0, Diagonal, L"towards u", 0.005);
            assertDirection(bendOnXY(ofTexel(0, 128, 255)), -Diagonal, 0, Diagonal, L"against u", 0.005);
            // green: along v
            assertDirection(bendOnXY(ofTexel(128, 255, 255)), 0, Diagonal, Diagonal, L"towards v", 0.005);
            assertDirection(bendOnXY(ofTexel(128, 0, 255)), 0, -Diagonal, Diagonal, L"against v", 0.005);
            Assert::AreEqual(
                One<Float>(), length3(bendOnXY(ofTexel(255, 255, 255))), Tolerance, L"of length 1", LINE_INFO()
            );

            // u along y, v against x: wherever the texture lies on the facet
            const auto turned = bendWith(
                ofTexel(255, 128, 255), OneZ<Float4>(), OneZ<Float4>(), direction(0, 0.5, 0), direction(-4, 0, 0)
            );
            assertDirection(turned, 0, Diagonal, Diagonal, L"towards u, which is y", 0.005);
            const auto turnedV = bendWith(
                ofTexel(128, 255, 255), OneZ<Float4>(), OneZ<Float4>(), direction(0, 0.5, 0), direction(-4, 0, 0)
            );
            assertDirection(turnedV, -Diagonal, 0, Diagonal, L"towards v, which is -x", 0.005);
        }

        TEST_METHOD(theStrengthScalesTheBend)
        {
            // half of the tilt: (0.5, 0, 1)
            const auto length = std::sqrt(1.25);
            assertDirection(
                bendOnXY(ofTexel(255, 128, 255, 0.5)), 0.5 / length, 0, 1 / length, L"half as far", 0.005
            );
            assertDirection(bendOnXY(ofTexel(255, 0, 255, 0)), 0, 0, 1, L"not at all");
        }

        TEST_METHOD(aMirroredDirectionOfVFlipsTheBendAlongIt)
        {
            const auto map = ofTexel(128, 255, 255);
            const auto mirrored =
                bendWith(map, OneZ<Float4>(), OneZ<Float4>(), direction(2, 0, 0), direction(0, -3, 0));
            assertDirection(mirrored, 0, -Diagonal, Diagonal, L"towards v, which is -y", 0.005);
            // the bend along u stays
            const auto alongU = bendWith(
                ofTexel(255, 128, 255), OneZ<Float4>(), OneZ<Float4>(), direction(2, 0, 0), direction(0, -3, 0)
            );
            assertDirection(alongU, Diagonal, 0, Diagonal, L"towards u", 0.005);
        }

        TEST_METHOD(theTangentIsPerpendicularToTheSmoothNormal)
        {
            // a smooth normal tilted 30 degrees towards u: the texel's red bends within the plane of the two
            const auto degrees = 3.14159265358979323846 / 180.0;
            const auto normal = direction(std::sin(30 * degrees), 0, std::cos(30 * degrees));
            const auto bent = bendWith(
                ofTexel(255, 128, 255), normal, OneZ<Float4>(), direction(1, 0, 0), direction(0, 1, 0)
            );
            // the tangent is 30 degrees below u: tangent + normal lies 45 degrees further towards u
            assertDirection(
                bent, std::sin(75 * degrees), 0, std::cos(75 * degrees), L"45 degrees further towards u", 0.005
            );
        }

        TEST_METHOD(readsTheMapAtTheTextureCoordinates)
        {
            // left: towards u, right: against u
            const NormalMap map(2, 1, {255, 128, 255, 255, 255, 128, 0, 255}, One<Float>());
            const auto bendAt = [&](const double u)
            {
                return NormalMap::bend(
                    map.sample(Float4(static_cast<Float>(u), Half<Float>(), Zero<Float>(), Zero<Float>())),
                    OneZ<Float4>(), OneZ<Float4>(), OneX<Float4>() + OneW<Float4>()
                );
            };
            assertDirection(bendAt(0.25), Diagonal, 0, Diagonal, L"the left texel", 0.005);
            assertDirection(bendAt(0.75), -Diagonal, 0, Diagonal, L"the right texel", 0.005);
            assertDirection(bendAt(0.5), 0, 0, 1, L"between them", 0.005);
        }

        TEST_METHOD(theNormalAndTheTangentCountAsTheInterpolationGivesThem)
        {
            // between corners both are shorter than 1 and not perpendicular: x T + y side cross(N, T) + z N of them as
            // they are, as MikkTSpace's bakers take them
            const auto mapped = direction(0.5, -0.25, 0.75);
            const auto normal = direction(0, 0.1, 0.9);
            for (const auto side : {1.0, -1.0})
            {
                const auto tangent = replaceW(direction(0.8, 0, 0.2), static_cast<Float>(side));
                // cross(N, T) = (0.1 * 0.2, 0.9 * 0.8, -0.1 * 0.8)
                const auto ex = 0.5 * 0.8 - 0.25 * side * 0.02;
                const auto ey = -0.25 * side * 0.72 + 0.75 * 0.1;
                const auto ez = 0.5 * 0.2 + 0.25 * side * 0.08 + 0.75 * 0.9;
                const auto length = std::sqrt(ex * ex + ey * ey + ez * ez);
                const auto bent = NormalMap::bend(mapped, normal, OneZ<Float4>(), tangent);
                assertDirection(bent, ex / length, ey / length, ez / length, L"their weighted sum");
                Assert::AreEqual(Zero<Float>(), w(bent), L"w 0", LINE_INFO());
            }
        }

        TEST_METHOD(withoutATangentTheNormalStays)
        {
            const auto mapped = ofTexel(255, 0, 255).sample(Zero<Float4>());
            const auto normal = direction(0.3, -0.2, 1);
            const auto expected = normalize3(normal);
            const auto none = NormalMap::bend(mapped, normal, OneZ<Float4>(), Zero<Float4>());
            assertDirection(none, x(expected), y(expected), z(expected), L"no tangent: the normal, normalized");
            const auto nan = std::numeric_limits<Float>::quiet_NaN();
            const auto noNumber = NormalMap::bend(mapped, normal, OneZ<Float4>(), Float4(nan));
            assertDirection(noNumber, x(expected), y(expected), z(expected), L"no number: the normal, normalized");
        }

        TEST_METHOD(aBendToTheFacetsOtherSideLeavesTheNormal)
        {
            // blue 0: into the surface
            const auto inwards = bendOnXY(ofTexel(128, 128, 0));
            Assert::IsTrue(allTrue(inwards == OneZ<Float4>()), L"as it was", LINE_INFO());

            // a smooth normal 80 degrees off the facet's, bent 45 degrees further
            const auto angle = 80.0 * 3.14159265358979323846 / 180.0;
            const auto normal = direction(std::sin(angle), 0, std::cos(angle));
            const auto map = ofTexel(255, 128, 255);
            const auto beyond = bendWith(map, normal, OneZ<Float4>(), direction(1, 0, 0), direction(0, 1, 0));
            // (normalized anew: within its rounding)
            assertDirection(beyond, x(normal), y(normal), z(normal), L"as it was", 1e-6);
            // bent back towards the facet's normal it is taken
            const auto back = bendWith(
                ofTexel(0, 128, 255), normal, OneZ<Float4>(), direction(1, 0, 0), direction(0, 1, 0)
            );
            assertDirection(
                back, std::sin(angle - 0.25 * 3.14159265358979323846), 0,
                std::cos(angle - 0.25 * 3.14159265358979323846), L"45 degrees back", 0.005
            );

            // a hit seen from behind: the normals of a facet turned around stay on their side
            const auto behind = bendWith(
                ofTexel(255, 128, 255), -OneZ<Float4>(), -OneZ<Float4>(), direction(1, 0, 0), direction(0, 1, 0)
            );
            assertDirection(behind, Diagonal, 0, -Diagonal, L"bent on the side it is on", 0.005);
        }

        // Texels tilted along u and against it in turn: the mean over many of them is flat
        TEST_METHOD(sampleFilteredTakesTheMeanOfItsNormals)
        {
            std::vector<unsigned char> texels;
            for (auto i = 0; i < 16 * 16; ++i)
            {
                const auto towardsU = static_cast<unsigned char>((i + i / 16) % 2 == 0 ? 255 : 0);
                texels.insert(texels.end(), {255, 255, towardsU, 255});
            }
            const NormalMap map(16, 16, texels, Half<Float>());
            const auto footprintOf = [](const double texelsWide)
            {
                const auto width = static_cast<Float>(texelsWide / 16);
                return Float4(width, Zero<Float>(), Zero<Float>(), width);
            };
            const auto place = Float4(static_cast<Float>(0.5 / 16), static_cast<Float>(0.5 / 16), Zero<Float>(),
                                      Zero<Float>());
            assertDirection(map.sample(place), 0.5, 0.5, 1, L"the texel: x and y times the strength");

            // half the footprint counts: up to two texels it is the point's normal, which the hit has already
            for (const auto texelsWide : {0.0, 1.0, 1.99})
            {
                Assert::IsTrue(
                    allTrue(map.sampleFiltered(place, footprintOf(texelsWide)) == Zero<Float4>()), L"within a texel",
                    LINE_INFO()
                );
            }
            for (const auto texelsWide : {4.0, 16.0, 1000.0})
            {
                const auto mean = map.sampleFiltered(place, footprintOf(texelsWide));
                // the bytes' mean, 127.5, rounds to 128: a 255th above 0, times the strength
                assertDirection(mean, 0, 0.5, 1, L"x cancels out, y stays", 1.01 * 0.5 / 255);
                Assert::AreEqual(One<Float>(), w(mean), L"w 1: a mean", LINE_INFO());
            }
            // halfway between the image and its first level
            assertDirection(
                map.sampleFiltered(place, footprintOf(2 * std::sqrt(2.0))), 0.25, 0.5, 1, L"between two levels", 0.005
            );
        }

        TEST_METHOD(sampleFilteredKeepsTheDetailAcrossALongFootprint)
        {
            // columns tilted along u and against it, four texels each
            std::vector<unsigned char> texels;
            for (auto i = 0; i < 64 * 64; ++i)
            {
                texels.insert(
                    texels.end(), {255, 255, static_cast<unsigned char>(i % 64 / 4 % 2 == 0 ? 255 : 0), 255}
                );
            }
            const NormalMap map(64, 64, texels, One<Float>());
            const auto place = Float4(static_cast<Float>(2.0 / 64), static_cast<Float>(0.4), Zero<Float>(),
                                      Zero<Float>());
            const auto narrow = static_cast<Float>(1.0 / 64);
            const auto wide = static_cast<Float>(32.0 / 64);
            const auto along = map.sampleFiltered(place, Float4(narrow, Zero<Float>(), Zero<Float>(), wide));
            assertDirection(along, 1, 1, 1, L"along the columns");
            const auto across = map.sampleFiltered(place, Float4(wide, Zero<Float>(), Zero<Float>(), narrow));
            assertDirection(across, 0, 1, 1, L"across them", 0.05);
        }
    };
}
