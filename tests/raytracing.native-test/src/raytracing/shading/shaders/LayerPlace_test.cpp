#include "raytracing_tests.h"

#include <raytracing/geometry/FacetIntersection.h>
#include <raytracing/shading/shaders/LayerPlace.h>
#include <shading/sampling.h>

#include <cmath>
#include <format>
#include <limits>

namespace raytracer::test
{
    TEST_CLASS(LayerPlaceTest)
    {
        static constexpr auto Tolerance = static_cast<Float>(1e-3);
        static constexpr auto Unlimited = std::numeric_limits<Float>::infinity();

        [[nodiscard]] static Float degrees(const double angle)
        {
            return static_cast<Float>(angle) * Pi<Float>() / static_cast<Float>(180);
        }

        // A hit at a height, on a slope of an angle to the level
        [[nodiscard]] static FacetIntersection hitAt(const double height, const double slope = 0.0)
        {
            FacetIntersection hit;
            hit.vertex = Float4(One<Float>(), static_cast<Float>(height), Two<Float>(), One<Float>());
            hit.smoothedNormal =
                Float4(std::sin(degrees(slope)), std::cos(degrees(slope)), Zero<Float>(), Zero<Float>());
            hit.surfaceNormal = hit.smoothedNormal;
            return hit;
        }

        // The share over many places of a level, at a height
        [[nodiscard]] static double meanShare(const LayerPlace& place, const Float width = Zero<Float>())
        {
            auto sum = 0.0;
            constexpr auto Count = 50000u;
            for (auto index = Zero<UInt_32>(); index < Count; ++index)
            {
                auto hit = hitAt(0.0);
                const auto point = shading::sequencePoint2D(5u, index) * Float4(static_cast<Float>(300));
                hit.vertex = Float4(x(point), Zero<Float>(), y(point), One<Float>());
                hit.width = width;
                sum += static_cast<double>(place.shareAt(hit));
            }
            return sum / Count;
        }

    public:
        TEST_METHOD(everywhereByDefault)
        {
            const auto place = LayerPlace();
            Assert::IsFalse(place.hasPatches(), L"no patches", LINE_INFO());
            for (const auto slope : {0.0, 45.0, 90.0, 180.0})
            {
                Assert::AreEqual(One<Float>(), place.shareAt(hitAt(-1000.0, slope)), L"low", LINE_INFO());
                Assert::AreEqual(One<Float>(), place.shareAt(hitAt(1e6, slope)), L"high", LINE_INFO());
            }
        }

        TEST_METHOD(betweenItsHeights)
        {
            auto place = LayerPlace();
            place.setHeights(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(4));
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(7.9)), Tolerance, L"below", LINE_INFO());
            Assert::AreEqual(Half<Float>(), place.shareAt(hitAt(10.0)), Tolerance, L"the lowest", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(15.0)), Tolerance, L"within", LINE_INFO());
            Assert::AreEqual(Half<Float>(), place.shareAt(hitAt(20.0)), Tolerance, L"the highest", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(22.1)), Tolerance, L"above", LINE_INFO());

            // one limit alone, and a sharp one
            place.setHeights(static_cast<Float>(10), Unlimited, Zero<Float>());
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(9.99)), L"sharp below", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(10.01)), L"sharp above", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(1e7)), L"far above", LINE_INFO());
            place.setHeights(-Unlimited, static_cast<Float>(10), Zero<Float>());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(-1e7)), L"far below", LINE_INFO());
            place.setHeights(Unlimited, Unlimited, Zero<Float>());
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(1e7)), L"above everything", LINE_INFO());
        }

        TEST_METHOD(betweenItsSlopes)
        {
            auto place = LayerPlace();
            place.setSlopes(degrees(30.0), degrees(60.0), degrees(10.0));
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(0.0, 0.0)), Tolerance, L"level", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(0.0, 24.9)), Tolerance, L"flatter", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(0.0, 35.1)), Tolerance, L"from 35", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(0.0, 54.9)), Tolerance, L"to 55", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), place.shareAt(hitAt(0.0, 65.1)), Tolerance, L"steeper", LINE_INFO());
            constexpr auto Coarse = static_cast<Float>(0.07);
            Assert::AreEqual(Half<Float>(), place.shareAt(hitAt(0.0, 30.0)), Coarse, L"30", LINE_INFO());
            Assert::AreEqual(Half<Float>(), place.shareAt(hitAt(0.0, 60.0)), Coarse, L"60", LINE_INFO());

            // the ends of the range are no limits, whatever blends
            place.setSlopes(Zero<Float>(), Pi<Float>(), degrees(90.0));
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(0.0, 0.0)), L"level", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.shareAt(hitAt(0.0, 180.0)), L"a ceiling", LINE_INFO());
        }

        TEST_METHOD(patchesCoverTheirShare)
        {
            for (const auto cover : {0.005, 0.05, 0.35, 0.5, 0.8, 0.97})
            {
                for (const auto softness : {0.0, 0.3, 1.0})
                {
                    auto place = LayerPlace();
                    place.setPatches(static_cast<Float>(cover), Two<Float>(), static_cast<Float>(softness), 4u);
                    Assert::IsTrue(place.hasPatches(), L"patches", LINE_INFO());
                    const auto mean = meanShare(place);
                    Assert::AreEqual(cover, mean, 0.015, std::format(L"{} {}", cover, softness).c_str(), LINE_INFO());
                    // wider than the patches: their share everywhere
                    Assert::AreEqual(cover, meanShare(place, Two<Float>()), 1e-4, L"far away", LINE_INFO());
                }
            }
        }

        TEST_METHOD(fullAndNoCoverHaveNoHoles)
        {
            for (const auto softness : {0.0, 0.3, 1.0})
            {
                auto place = LayerPlace();
                place.setPatches(One<Float>(), Two<Float>(), static_cast<Float>(softness), 4u);
                Assert::AreEqual(1.0, meanShare(place), L"all of it", LINE_INFO());
                place.setPatches(Zero<Float>(), Two<Float>(), static_cast<Float>(softness), 4u);
                Assert::AreEqual(0.0, meanShare(place), L"none", LINE_INFO());
            }
        }

        TEST_METHOD(sharpPatchesAreAllOrNothing)
        {
            auto place = LayerPlace();
            place.setPatches(Half<Float>(), Two<Float>(), Zero<Float>(), 4u);
            auto covered = 0;
            auto free = 0;
            for (auto index = 0; index < 1000; ++index)
            {
                auto hit = hitAt(0.0);
                hit.vertex = Float4(static_cast<Float>(index), Zero<Float>(), Zero<Float>(), One<Float>());
                const auto share = place.shareAt(hit);
                covered += share == One<Float>() ? 1 : 0;
                free += share == Zero<Float>() ? 1 : 0;
            }
            Assert::IsTrue(covered + free > 990, L"no mixtures", LINE_INFO());
            Assert::IsTrue(covered > 300 && free > 300, L"both", LINE_INFO());
        }
    };
}
