#include "raytracing_tests.h"

#include <raytracing/shading/sky/air_transmittance.h>

namespace raytracer::test
{
    TEST_CLASS(AirTransmittanceTest)
    {
    public:
        // Straight up at 550 nm: the molecules' optical depth 0.1, no haze to speak of at the turbidity 1, 0.2 at 3
        TEST_METHOD(dimsAStarOverhead)
        {
            const auto wavelengths = Float8(static_cast<Float>(550));
            const auto tolerance = static_cast<Float>(2e-3);
            Assert::AreEqual(
                static_cast<Float>(0.905), x1(sky::airTransmittance(One<Float>(), One<Float>(), wavelengths)),
                tolerance, L"clear", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.740), x1(sky::airTransmittance(One<Float>(), static_cast<Float>(3), wavelengths)),
                tolerance, L"hazy", LINE_INFO()
            );
        }

        // Towards the horizon the way through the air is up to 38 times as long, and blue light is lost first
        TEST_METHOD(dimsAndReddensTowardsTheHorizon)
        {
            const auto red = static_cast<Float>(650);
            const auto wavelengths = Float8(Float4(static_cast<Float>(450), static_cast<Float>(550), red, red));
            const auto high = sky::airTransmittance(Half<Float>(), Two<Float>(), wavelengths);
            const auto low = sky::airTransmittance(static_cast<Float>(0.05), Two<Float>(), wavelengths);
            Assert::IsTrue(allTrue(low < high), L"dimmer", LINE_INFO());
            const auto left = low / high;
            Assert::IsTrue(left[0] < left[1] && left[1] < left[2], L"redder", LINE_INFO());
            const auto horizon = sky::airTransmittance(Zero<Float>(), Two<Float>(), wavelengths);
            Assert::IsTrue(allTrue((horizon >= Zero<Float8>()) & (horizon < low)), L"the horizon", LINE_INFO());
        }
    };
}
