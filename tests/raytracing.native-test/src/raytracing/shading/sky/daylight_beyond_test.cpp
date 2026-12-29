#include "raytracing_tests.h"

#include <raytracing/shading/sky/daylight_beyond.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS (DaylightBeyondTest)
    {
        public
        :
        static constexpr auto Tolerance = static_cast<Float>(1e-4);

        static Float8 at(const Float first, const Float step)
        {
            return Float8(first) + Float8(step) * Float8(
                Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
        }

        // The sky model's own bands stay as they are
        TEST_METHOD(isOneWithinTheBands)
        {
            const auto wavelengths = at(static_cast<Float>(320), static_cast<Float>(57));
            Assert::IsTrue(
                allTrue(abs(sky::sunBeyond(wavelengths) - One<Float8>()) < Float8(Tolerance)), L"the sun's", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(abs(sky::skyBeyond(wavelengths) - One<Float8>()) < Float8(Tolerance)), L"the sky's", LINE_INFO()
            );
        }

        // Oxygen at 760 nm and water around 940 nm are dark against their surroundings, ozone ends the ultraviolet
        TEST_METHOD(theAirTakesItsBands)
        {
            const auto sun = [](const int wavelength)
            {
                return x1(sky::sunBeyond(Float8(static_cast<Float>(wavelength))));
            };
            Assert::IsTrue(sun(760) < static_cast<Float>(0.75) * sun(780), L"oxygen", LINE_INFO());
            Assert::IsTrue(sun(940) < static_cast<Float>(0.4) * sun(870), L"water", LINE_INFO());
            Assert::IsTrue(sun(305) < static_cast<Float>(0.1), L"ozone", LINE_INFO());
            Assert::AreEqual(sun(1110), sun(1300), Tolerance, L"held in the infrared", LINE_INFO());
            Assert::AreEqual(sun(300), sun(250), Tolerance, L"held in the ultraviolet", LINE_INFO());
        }

        // Scattering falls with the wavelength: the infrared sky is darker than the sun's light tells
        TEST_METHOD(theSkyIsDarkerInTheInfrared)
        {
            const auto wavelengths = at(static_cast<Float>(800), static_cast<Float>(40));
            Assert::IsTrue(
                allTrue(sky::skyBeyond(wavelengths) < sky::sunBeyond(wavelengths)), L"less scattered", LINE_INFO()
            );
        }
    };
}
