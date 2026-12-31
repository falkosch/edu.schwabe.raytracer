#include "raytracing_tests.h"

#include <raytracing/geometry/SceneIntersection.h>

namespace raytracer::test
{
    TEST_CLASS(SceneIntersectionTest)
    {
        static constexpr auto Tolerance = static_cast<Float>(1e-4);

        // An upward facing hit of a ray of the direction
        [[nodiscard]] static SceneIntersection levelHit(const Float4& direction)
        {
            SceneIntersection hit;
            hit.surfaceNormal = OneY<Float4>();
            hit.smoothedNormal = OneY<Float4>();
            hit.reflectAlong(direction);
            return hit;
        }

        [[nodiscard]] static Float4 direction(const double x, const double y, const double z)
        {
            return normalize3(
                Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>())
            );
        }

    public:
        TEST_METHOD(takesTheNormalAndReflectsByIt)
        {
            const auto down = direction(0.1, -1, 0);
            const auto normal = direction(0.2, 1, -0.1);
            auto hit = levelHit(down);
            hit.bend(normal, down);
            Assert::AreEqual(One<Float>(), dot3(hit.smoothedNormal, normal), Tolerance, L"the normal", LINE_INFO());
            Assert::AreEqual(dot3(normal, down), x(hit.smoothedNdotI), Tolerance, L"the cosine", LINE_INFO());
            const auto mirrored = down - normal * Float4(Two<Float>() * dot3(normal, down));
            Assert::AreEqual(One<Float>(), dot3(hit.reflectedDirection, mirrored), Tolerance, L"mirror", LINE_INFO());
            Assert::IsTrue(allTrue(hit.surfaceNormal == OneY<Float4>()), L"the surface stays", LINE_INFO());
        }

        TEST_METHOD(normalsFaceTheRayAsTheSurfaceDoes)
        {
            // at the outline of a coarse mesh the smoothed normal turns away before the facet does
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                const auto ray = direction(1, -0.1 * static_cast<double>(side), 0);
                SceneIntersection hit;
                hit.surfaceNormal = OneY<Float4>();
                hit.smoothedNormal = direction(0.3 * static_cast<double>(side), 1, 0.2);
                const auto away = hit.smoothedNormal;
                Assert::IsTrue(dot3(away, ray) * side > Zero<Float>(), L"away from the ray", LINE_INFO());
                hit.reflectAlong(ray);
                Assert::IsTrue(x(hit.smoothedNdotI) * side < Zero<Float>(), L"towards it", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), x(hit.smoothedNdotI), static_cast<Float>(2e-3), L"just so",
                                 LINE_INFO());
                Assert::AreEqual(One<Float>(), length3(hit.smoothedNormal), Tolerance, L"a unit vector", LINE_INFO());
                Assert::IsTrue(dot3(hit.smoothedNormal, away) > static_cast<Float>(0.97), L"near it", LINE_INFO());
                Assert::IsTrue(allTrue(hit.surfaceNormal == OneY<Float4>()), L"the surface stays", LINE_INFO());

                const auto facing = direction(-0.3 * static_cast<double>(side), 1, 0.2);
                Assert::IsTrue(allTrue(hit.facingAs(facing, ray) == facing), L"stays where it does", LINE_INFO());
            }
        }

        TEST_METHOD(theSameNormalChangesNothing)
        {
            const auto down = direction(0.7, -0.001, 0.2);
            const auto before = levelHit(down);
            auto hit = before;
            hit.bend(before.smoothedNormal, down);
            Assert::IsTrue(allTrue(hit.smoothedNormal == before.smoothedNormal), L"normal", LINE_INFO());
            Assert::IsTrue(allTrue(hit.reflectedDirection == before.reflectedDirection), L"mirror", LINE_INFO());
        }

        TEST_METHOD(mirroredRaysStayOnTheirSide)
        {
            // steep normals under rays that graze the surface: none turns away from the ray, and no mirrored ray goes
            // below the smooth surface, from above and from inside
            auto below = 0;
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                for (auto index = 0; index < 400; ++index)
                {
                    const auto rise = (index % 20 + 1) * 0.01;
                    const auto ray = direction(1, -rise * static_cast<double>(side), 0);
                    const auto angle = index * 2.4;
                    const auto steep = 0.2 + index % 7;
                    const auto normal = direction(steep * std::cos(angle), 1, steep * std::sin(angle));
                    auto hit = levelHit(ray);
                    hit.bend(normal, ray);
                    Assert::IsTrue(x(hit.smoothedNdotI) * side < Zero<Float>(), L"towards the ray", LINE_INFO());
                    Assert::IsTrue(y(hit.reflectedDirection) * side > Zero<Float>(), L"above", LINE_INFO());
                    Assert::AreEqual(One<Float>(), length3(hit.smoothedNormal), Tolerance, L"length", LINE_INFO());
                    const auto mirrored = ray - normal * Float4(Two<Float>() * dot3(normal, ray));
                    below += y(mirrored) * side < Zero<Float>() ? 1 : 0;
                }
            }
            Assert::IsTrue(below > 100, L"many would have gone below", LINE_INFO());
        }

        TEST_METHOD(aNormalThatIsNoNumberLeavesTheSurface)
        {
            const auto down = direction(0.1, -1, 0);
            const auto nothing = std::numeric_limits<Float>::quiet_NaN();
            auto hit = levelHit(down);
            hit.bend(Float4(nothing, nothing, nothing, Zero<Float>()), down);
            Assert::IsTrue(allTrue(hit.smoothedNormal == OneY<Float4>()), L"smooth", LINE_INFO());
        }
    };
}
