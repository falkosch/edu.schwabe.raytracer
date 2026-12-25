#include "raytracing_tests.h"

#include <raytracing/shading/RayCone.h>

#include <cmath>
#include <numbers>

namespace raytracer::test
{
    TEST_CLASS(RayConeTest)
    {
        static Float real(const double value)
        {
            return static_cast<Float>(value);
        }

        static void
        assertNear(const double expected, const Float actual, const double tolerance, const wchar_t* message)
        {
            Assert::AreEqual(expected, static_cast<double>(actual), tolerance, message, LINE_INFO());
        }

        // u along x and v along z, a repeat of the texture each half and quarter of a unit
        static SurfaceDifferentials floor()
        {
            return {OneX<Float4>() * Float4(real(2)), OneZ<Float4>() * Float4(real(4))};
        }

    public:
        TEST_METHOD(withoutExtentNothingIsFiltered)
        {
            const auto cone = RayCone();
            Assert::IsFalse(cone.hasExtent(), L"the default", LINE_INFO());
            Assert::IsFalse(cone.after(real(100)).hasExtent(), L"farther along", LINE_INFO());
            Assert::IsFalse(cone.withLobeShare(4, One<Float>()).hasExtent(), L"a lobe's sample", LINE_INFO());
            const auto footprint = cone.footprint(-OneY<Float4>(), OneY<Float4>(), floor());
            Assert::IsTrue(allTrue(footprint == Zero<Float4>()), L"footprint", LINE_INFO());
        }

        // A floor seen from 10 away under an angle: the footprint is the cone's width across the view and the width per
        // the cosine along it
        TEST_METHOD(aFloorsFootprintIsTheConesPerTheCosine)
        {
            const auto spread = 0.002;
            const auto distance = 10.0;
            for (const auto degrees : {0.0, 30.0, 60.0, 80.0, 85.0})
            {
                const auto angle = degrees * std::numbers::pi / 180.0;
                const auto direction =
                    Float4(real(std::sin(angle)), real(-std::cos(angle)), Zero<Float>(), Zero<Float>());
                const auto footprint = RayCone(Zero<Float>(), real(spread))
                                           .after(real(distance))
                                           .footprint(direction, OneY<Float4>(), floor());
                const auto width = spread * distance;
                // the diameters may come in either order and turned around: by the squares of u and v
                const auto squares = footprint * footprint;
                assertNear(
                    2.0 * width / std::cos(angle), std::sqrt(x(squares) + z(squares)), 1e-5 / std::cos(angle), L"along"
                );
                assertNear(4.0 * width, std::sqrt(y(squares) + w(squares)), 1e-5, L"across");
            }
        }

        TEST_METHOD(aConeNarrowsAndWidensAgain)
        {
            const auto cone = RayCone(real(0.1), real(-0.05));
            assertNear(0.05, cone.after(One<Float>()).width, 1e-6, L"before its focus");
            const auto beyond = cone.after(real(4));
            assertNear(0.1, beyond.width, 1e-6, L"beyond it");
            assertNear(0.05, beyond.spread, 1e-6, L"widening");
        }

        // Two rays beside each other onto a sphere, close to its normal, against the cone between them: from outside
        // and inside, reflected and refracted into and out of glass
        TEST_METHOD(curvedMirrorsAndLensesTurnRaysAsTheConeTells)
        {
            const auto radius = 2.0;
            const auto width = 0.002;
            for (const auto inside : {false, true})
            {
                // the hit's normal points to the ray's side: along +y (the sphere's point below or above the ray)
                const auto normalAt = [&](const double across)
                {
                    const auto tilt = (inside ? -across : across) / radius;
                    return Float4(real(std::sin(tilt)), real(std::cos(tilt)), Zero<Float>(), Zero<Float>());
                };
                const auto curvature = (inside ? -1.0 : 1.0) / radius;
                // rays that spread already by a part of it
                const auto spread = 0.3 * width;
                const auto rayAt = [&](const double side)
                {
                    const auto tilt = side * 0.5 * spread;
                    return Float4(real(std::sin(tilt)), real(-std::cos(tilt)), Zero<Float>(), Zero<Float>());
                };
                const auto between = [&](const auto& turn)
                {
                    const auto right = turn(rayAt(1.0), normalAt(0.5 * width));
                    const auto left = turn(rayAt(-1.0), normalAt(-0.5 * width));
                    return static_cast<double>(x(right)) - static_cast<double>(x(left));
                };
                const auto cone = RayCone(real(width), real(spread));

                const auto reflected = between([](const Float4& direction, const Float4& normal)
                {
                    return direction - Two<Float4>() * dot3v(direction, normal) * normal;
                });
                assertNear(reflected, cone.reflected(real(curvature), One<Float>()).spread, 2e-6, L"reflected");

                for (const auto eta : {1.0 / 1.5, 1.5})
                {
                    const auto refracted = between([&](const Float4& direction, const Float4& normal)
                    {
                        const auto cosine = -static_cast<double>(dot3(direction, normal));
                        const auto other = std::sqrt(1.0 - eta * eta * (1.0 - cosine * cosine));
                        return direction * Float4(real(eta)) - normal * Float4(real(other - eta * cosine));
                    });
                    assertNear(
                        refracted, cone.refracted(real(eta), real(curvature), One<Float>(), One<Float>()).spread, 2e-6,
                        L"refracted"
                    );
                }
            }
        }

        // All samples of a lobe together cover its directions: 16 even samples of the hemisphere an eighth of pi each
        TEST_METHOD(aLobesSampleStandsForItsShare)
        {
            const auto density = 1.0 / (2.0 * std::numbers::pi);
            const auto cone = RayCone(real(0.01), real(0.001)).withLobeShare(1000, real(density));
            const auto angle = 2.0 * std::sqrt(2.0 * std::numbers::pi / 1000.0 / std::numbers::pi);
            assertNear(std::hypot(angle, 0.001), cone.angle(), 1e-5, L"its solid angle");
            assertNear(0.01 + 0.5 * std::hypot(angle, 0.001), cone.after(Half<Float>()).width, 1e-5, L"along the ray");
            assertNear(std::hypot(angle, 0.001), cone.after(Half<Float>()).angle(), 1e-5, L"counted once");
            assertNear(0.01, cone.width, 1e-7, L"as wide as before where it starts");
            const auto rare = RayCone(real(0.01), Zero<Float>()).withLobeShare(1, Zero<Float>());
            assertNear(static_cast<double>(RayCone::MaxLobeSpread), rare.angle(), 1e-5, L"bounded");
        }
    };
}
