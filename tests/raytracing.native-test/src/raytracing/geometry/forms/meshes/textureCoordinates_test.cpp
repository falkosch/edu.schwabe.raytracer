#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/textureCoordinates.h>

#include <cmath>
#include <numbers>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        // The spherical texture coordinates of the facet with those corners
        [[nodiscard]] FacetTexCoords4 sphericalCoordinates(const Float3& a, const Float3& b, const Float3& c)
        {
            const auto position = [](const Float3& corner) { return convert<Float4>(corner, One<Float>()); };
            std::vector<FacetTexCoords4> texCoords;
            computeTexCoordsSpherical({position(a), position(b), position(c)}, {UInt3(0, 1, 2)}, texCoords);
            Assert::AreEqual(ASizeT{1}, texCoords.size(), L"one per facet", LINE_INFO());
            return texCoords[0];
        }

        void assertAt(const double u, const double v, const Float4& texCoord, const wchar_t* const what)
        {
            constexpr auto Tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(static_cast<Float>(u), x(texCoord), Tolerance, what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(v), y(texCoord), Tolerance, what, LINE_INFO());
        }
    }

    TEST_CLASS(TextureCoordinatesTest)
    {
    public:
        TEST_METHOD(sphericalCoordinatesTurnAroundTheYAxis)
        {
            const auto facet = sphericalCoordinates(OneX<Float3>(), OneZ<Float3>(), OneY<Float3>());
            const auto between = sphericalCoordinates(
                Float3(Two<Float>(), Two<Float>(), Zero<Float>()), OneX<Float3>(), OneZ<Float3>()
            );
            Assert::AreEqual(
                static_cast<Float>(0.25), std::abs(x(facet.v0) - x(facet.v1)), static_cast<Float>(1e-5),
                L"a quarter turn", LINE_INFO()
            );
            Assert::AreEqual(Half<Float>(), y(facet.v0), static_cast<Float>(1e-5), L"at half the height", LINE_INFO());
            Assert::AreEqual(Half<Float>(), y(facet.v1), static_cast<Float>(1e-5), L"at half the height", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.25), std::abs(y(between.v0) - Half<Float>()), static_cast<Float>(1e-5),
                L"by the angle, whatever the distance", LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>(), std::abs(y(facet.v2) - Half<Float>()), static_cast<Float>(1e-5), L"at a pole",
                LINE_INFO()
            );
        }

        TEST_METHOD(sphericalCoordinatesRunOnAcrossTheirSeam)
        {
            // around the whole axis in steps of 20 degrees, one facet across the seam among them: no facet's corners
            // are further apart than they lie on the sphere, and each corner has its own direction's coordinates (or
            // those a turn on)
            constexpr auto Steps = 18;
            const auto at = [](const double step, const double height)
            {
                const auto angle = step * 2.0 * std::numbers::pi / Steps;
                return Float3(
                    static_cast<Float>(std::cos(angle)), static_cast<Float>(height), static_cast<Float>(std::sin(angle))
                );
            };
            for (auto step = 0; step < Steps; ++step)
            {
                for (const auto shift : {0.0, 0.3, 0.7})
                {
                    const auto facet = sphericalCoordinates(
                        at(step + shift, -0.2), at(step + shift + 1.0, -0.2), at(step + shift + 0.5, 0.2)
                    );
                    const auto us = Float4(x(facet.v0), x(facet.v1), x(facet.v2), x(facet.v2));
                    const auto extent = maxv(us) - minv(us);
                    Assert::AreEqual(
                        static_cast<Float>(1.0 / Steps), x(extent), static_cast<Float>(1e-4), L"a step wide",
                        LINE_INFO()
                    );
                    Assert::IsTrue(
                        allTrue((us >= Zero<Float4>()) & (us < Float4(static_cast<Float>(1.5)))), L"from 0 on",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(sphericalCoordinatesOfTheOriginAreNumbers)
        {
            const auto facet = sphericalCoordinates(Zero<Float3>(), OneX<Float3>(), OneY<Float3>());
            for (const auto& corner : {facet.v0, facet.v1, facet.v2})
            {
                Assert::IsTrue(allTrue(corner == corner), L"no corner without a number", LINE_INFO());
            }
        }

        TEST_METHOD(orthogonalCoordinatesAreThePlanes)
        {
            std::vector<FacetTexCoords4> texCoords;
            computeTexCoordsOrtho(
                {OneW<Float4>(), Float4(2, 0, 3, 1), Float4(0, 5, 1, 1)}, {UInt3(0, 1, 2)}, OneX<Float4>(),
                OneZ<Float4>(), texCoords
            );
            assertAt(0, 0, texCoords[0].v0, L"the origin");
            assertAt(2, 3, texCoords[0].v1, L"x and z");
            assertAt(0, 1, texCoords[0].v2, L"y doesn't count");
        }
    };
}
