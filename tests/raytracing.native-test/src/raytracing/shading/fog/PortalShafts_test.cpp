#include "fog_test_scenes.h"

#include <raytracing/shading/EnvironmentPortals.h>
#include <raytracing/shading/fog/PortalShafts.h>

#include <span>

namespace raytracer::test
{
    TEST_CLASS(PortalShaftsTest)
    {
        // Whether the distances (one) lie in a shaft
        static bool contains(const PortalShafts& shafts, const double distance)
        {
            return allTrue(shafts.contain(Float8(static_cast<Float>(distance))));
        }

        // A window in the ceiling at the height 2, 2 wide along x around x = 0.5 and 1 along z
        static EnvironmentPortals ceilingWindow()
        {
            const auto window = EnvironmentPortal(
                pointOf(0.5, 2, 0), OneX<Float4>(), OneZ<Float4>(), One<Float>(), Half<Float>()
            );
            return EnvironmentPortals(std::span(&window, 1));
        }

        TEST_METHOD(theSunComesInBehindThePortal)
        {
            const auto portals = ceilingWindow();
            const auto ray = Ray(pointOf(-4, 0, 0), directionOf(1, 0, 0));
            const auto shaftsTo = [&](const Float4& toLight, const double spread)
            {
                return PortalShafts(
                    portals, toLight, static_cast<Float>(spread), ray, Zero<Float>(), static_cast<Float>(10)
                );
            };
            // from straight above: x from -0.5 to 1.5
            const auto above = shaftsTo(directionOf(0, 1, 0), 0);
            for (const auto& [distance, inside] : {std::pair{3.4, false}, {3.6, true}, {5.4, true}, {5.6, false}})
            {
                Assert::AreEqual(inside, contains(above, distance), L"above", LINE_INFO());
            }
            // from x: the shaft goes back by as much as it comes down
            const auto slanted = shaftsTo(directionOf(1, 1, 0), 0);
            for (const auto& [distance, inside] : {std::pair{1.4, false}, {1.6, true}, {3.4, true}, {3.6, false}})
            {
                Assert::AreEqual(inside, contains(slanted, distance), L"slanted", LINE_INFO());
            }
            // a wide sun's is wider
            Assert::IsTrue(contains(shaftsTo(directionOf(0, 1, 0), 0.2), 3.3), L"wide", LINE_INFO());
            // beside it and with the sun below: none
            const auto beside = Ray(pointOf(-4, 0, 2), directionOf(1, 0, 0));
            const PortalShafts none(
                portals, directionOf(0, 1, 0), Zero<Float>(), beside, Zero<Float>(), static_cast<Float>(10)
            );
            Assert::IsFalse(contains(none, 4.5), L"beside", LINE_INFO());
            Assert::IsFalse(contains(shaftsTo(directionOf(0, -1, 0), 0), 4.5), L"below", LINE_INFO());
        }

        TEST_METHOD(outsideTheRoomIsLit)
        {
            const auto up = Ray(pointOf(3, 0, 0), directionOf(0, 1, 0));
            const PortalShafts shafts(
                ceilingWindow(), directionOf(0, 1, 0), Zero<Float>(), up, Zero<Float>(), static_cast<Float>(5)
            );
            Assert::IsFalse(contains(shafts, 1.9), L"in the room", LINE_INFO());
            Assert::IsTrue(contains(shafts, 2.1), L"above it", LINE_INFO());
        }
    };
}
