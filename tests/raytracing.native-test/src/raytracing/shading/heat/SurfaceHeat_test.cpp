#include "raytracing_tests.h"

#include <raytracing/shading/heat/SurfaceHeat.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS (SurfaceHeatTest)
    {
        public
        :
        static constexpr auto Air = static_cast<Float>(290);
        static constexpr auto Inside = static_cast<Float>(310);

        static SurfaceHeat heat(const bool held)
        {
            SurfaceHeat result;
            result.balance = {Air, Inside, static_cast<Float>(2.8), Zero<Float>(), static_cast<Float>(0.9)};
            result.held = held;
            return result;
        }

        TEST_METHOD(aHeldSurfaceStaysAtItsTemperature)
        {
            const auto held = heat(true);
            Assert::AreEqual(Inside, held.temperature(Zero<Float>()), L"its own", LINE_INFO());
            Assert::AreEqual(Inside, held.temperature(static_cast<Float>(1000)), L"in the sun too", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), held.radiatedShare(Inside), L"sends nothing back", LINE_INFO());
        }

        TEST_METHOD(aFreeOneTakesItsPowerAndTheLight)
        {
            auto free = heat(false);
            Assert::AreEqual(Air, free.temperature(Zero<Float>()), L"the air's", LINE_INFO());
            const auto lit = free.temperature(static_cast<Float>(300));
            Assert::IsTrue(lit > Air + static_cast<Float>(20), L"warmed", LINE_INFO());
            free.power = static_cast<Float>(100);
            Assert::AreEqual(
                lit, free.temperature(static_cast<Float>(200)), static_cast<Float>(1e-3), L"of both", LINE_INFO()
            );
            Assert::AreEqual(free.balance.radiatedShare(lit), free.radiatedShare(lit), L"the balance's", LINE_INFO());
            free.offset = static_cast<Float>(7);
            Assert::AreEqual(
                lit + free.offset, free.temperature(static_cast<Float>(200)), static_cast<Float>(1e-3),
                L"the pattern's", LINE_INFO()
            );
        }
    };
}
