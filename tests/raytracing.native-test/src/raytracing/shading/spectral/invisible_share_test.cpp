#include "raytracing_tests.h"

#include <raytracing/shading/spectral/invisible_share.h>

namespace raytracer::spectral::test
{
    TEST_CLASS (InvisibleShareTest)
    {
        public
        :
        // Nothing over the visible, all beyond, half in the middle of the edges, never outside 0 and 1
        TEST_METHOD(setsInOverTheEdgesOfTheVisible)
        {
            const auto wavelengths = Float8(
                static_cast<Float>(300), static_cast<Float>(380), static_cast<Float>(400), static_cast<Float>(420),
                static_cast<Float>(680), static_cast<Float>(715), static_cast<Float>(750), static_cast<Float>(1100)
            );
            const auto one = One<Float>();
            const auto half = Half<Float>();
            const auto none = Zero<Float>();
            const auto infrared = nearInfraredShare(wavelengths);
            const auto ultraviolet = ultravioletShare(wavelengths);
            const auto expectedInfrared = Float8(none, none, none, none, none, half, one, one);
            const auto expectedUltraviolet = Float8(one, one, half, none, none, none, none, none);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(
                    expectedInfrared[lane], infrared[lane], static_cast<Float>(1e-5), L"infrared", LINE_INFO()
                );
                Assert::AreEqual(
                    expectedUltraviolet[lane], ultraviolet[lane], static_cast<Float>(1e-5), L"ultraviolet", LINE_INFO()
                );
            }
        }
    };
}
