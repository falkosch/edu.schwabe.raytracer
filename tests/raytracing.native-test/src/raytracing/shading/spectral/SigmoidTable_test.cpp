#include "raytracing_tests.h"

#include "raytracing/shading/spectral/SigmoidTable.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (SigmoidTableTest)
    {
        static constexpr auto Last = SigmoidTable::Resolution - 1;

    public:
        TEST_METHOD(everyNodeIsItsColour)
        {
            // the fit's CIE76 difference at the worst node (its brightness above 1e-4): it stops at 0.01, a few
            // saturated nodes take longer than its steps
            Assert::IsTrue(SigmoidTable::tables().largestDifference() < 0.02, L"within 0.02", LINE_INFO());
        }

        TEST_METHOD(brightnessNodesCrowdNearBlackAndTheBrightest)
        {
            const auto& table = SigmoidTable::tables();
            Assert::AreEqual(Zero<Float>(), table.brightnessNode(0), L"from black", LINE_INFO());
            Assert::AreEqual(One<Float>(), table.brightnessNode(Last), L"to the brightest", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), table.brightnessNode(Last / 2) + table.brightnessNode(Last / 2 + 1),
                static_cast<Float>(1e-6), L"symmetric", LINE_INFO()
            );
            Assert::IsTrue(table.brightnessNode(1) < static_cast<Float>(1e-5), L"near black", LINE_INFO());
        }

        TEST_METHOD(lookupsAtNodesAreTheNodes)
        {
            // a colour on a node: its table by the largest channel, the others per it on the steps
            const auto& table = SigmoidTable::tables();
            const auto brightness = table.brightnessNode(40);
            const auto steps = static_cast<Float>(Last);
            const auto rgb = Float4(
                static_cast<Float>(10) / steps * brightness, brightness, static_cast<Float>(25) / steps * brightness,
                Zero<Float>()
            );
            // green the largest: blue after it (x 25), red after that (y 10)
            const auto expected = table.node(1, 40, 10, 25);
            const auto actual = table.coefficients(rgb);
            const auto tolerance = static_cast<Float>(1e-4) * (One<Float4>() + abs(expected));
            Assert::IsTrue(allTrue3(abs(actual - expected) <= tolerance), L"the node's coefficients", LINE_INFO());
        }

        TEST_METHOD(spectraLieWithinZeroAndOne)
        {
            const auto t = Float8(
                Zero<Float>(), static_cast<Float>(0.125), static_cast<Float>(0.25), static_cast<Float>(0.375),
                Half<Float>(), static_cast<Float>(0.625), static_cast<Float>(0.75), One<Float>()
            );
            const auto steep = sigmoidSpectrum(
                Float4(static_cast<Float>(-400), static_cast<Float>(300), static_cast<Float>(-40), Zero<Float>()), t
            );
            Assert::IsTrue(allTrue(steep >= Zero<Float8>()) && allTrue(steep <= One<Float8>()), L"steep", LINE_INFO());
            const auto flat = sigmoidSpectrum(Zero<Float4>(), t);
            Assert::IsTrue(allTrue(flat == Half<Float8>()), L"0 is a flat half", LINE_INFO());
        }
    };
}
