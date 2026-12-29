#include "raytracing_tests.h"

#include <raytracing/shading/heat/water_vapour.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS (WaterVapourTest)
    {
        public
        :
        // Saturated air, from the tables of the water vapour's density
        TEST_METHOD(followsTheSaturatedAirsTables)
        {
            for (const auto& [celsius, density] : {std::pair{0.0, 4.85}, std::pair{10.0, 9.4}, std::pair{20.0, 17.3},
                                                   std::pair{30.0, 30.4}})
            {
                const auto kelvin = static_cast<Float>(celsius + 273.15);
                Assert::AreEqual(
                    density, static_cast<double>(waterVapour(kelvin, One<Float>())), 0.03 * density, L"g / m^3",
                    LINE_INFO()
                );
                Assert::AreEqual(
                    Half<Float>() * waterVapour(kelvin, One<Float>()), waterVapour(kelvin, Half<Float>()),
                    static_cast<Float>(1e-4), L"half as humid", LINE_INFO()
                );
            }
            Assert::IsTrue(
                waterVapour(static_cast<Float>(1000), One<Float>()) < static_cast<Float>(700), L"no more than steam",
                LINE_INFO()
            );
        }
    };
}
