#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (WavelengthsTest)
    {
        public
        :
        TEST_METHOD(wrapToVisibleInRange)
        {
            Assert::AreEqual(
                static_cast<Float>(500), wrapToVisible(static_cast<Float>(500)), L"in-range unchanged", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(380), wrapToVisible(static_cast<Float>(380)), L"lower bound", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(779), wrapToVisible(static_cast<Float>(779)), L"just below upper bound", LINE_INFO()
            );
        }

        TEST_METHOD(wrapToVisibleWrapsUpperBound)
        {
            Assert::AreEqual(
                static_cast<Float>(380), wrapToVisible(static_cast<Float>(780)), static_cast<Float>(1e-5),
                L"780 wraps to 380", LINE_INFO()
            );
        }

        TEST_METHOD(wrapToVisibleWrapsAboveRange)
        {
            Assert::AreEqual(
                static_cast<Float>(430), wrapToVisible(static_cast<Float>(830)), static_cast<Float>(1e-5),
                L"830 wraps to 430", LINE_INFO()
            );
        }

        TEST_METHOD(wavelengthsAtBase)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto tol = static_cast<Float>(1e-3);
            Assert::AreEqual(static_cast<Float>(380), x1(w), tol, L"lane 0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA, x2(w), tol, L"lane 1", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 2, x3(w), tol, L"lane 2", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 3, x4(w), tol, L"lane 3", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 4, x5(w), tol, L"lane 4", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 5, x6(w), tol, L"lane 5", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 6, x7(w), tol, L"lane 6", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380) + DELTA_LAMBDA * 7, x8(w), tol, L"lane 7", LINE_INFO());
        }

        TEST_METHOD(wavelengthsAtOffset)
        {
            const auto w = wavelengthsAt(static_cast<Float>(500));
            const auto tol = static_cast<Float>(1e-3);
            Assert::AreEqual(static_cast<Float>(500), x1(w), tol, L"lane 0", LINE_INFO());
            Assert::AreEqual(wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA), x2(w), tol, L"lane 1", LINE_INFO());
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 2), x3(w), tol, L"lane 2", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 3), x4(w), tol, L"lane 3", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 4), x5(w), tol, L"lane 4", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 5), x6(w), tol, L"lane 5", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 6), x7(w), tol, L"lane 6", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(500) + DELTA_LAMBDA * 7), x8(w), tol, L"lane 7", LINE_INFO()
            );
        }

        TEST_METHOD(wavelengthsAtWrapsCorrectly)
        {
            const auto w = wavelengthsAt(static_cast<Float>(740));
            const auto tol = static_cast<Float>(1e-3);
            Assert::AreEqual(static_cast<Float>(740), x1(w), tol, L"lane 0: 740", LINE_INFO());
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(740) + DELTA_LAMBDA), x2(w), tol, L"lane 1 wraps", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(740) + DELTA_LAMBDA * 2), x3(w), tol, L"lane 2 wraps", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(740) + DELTA_LAMBDA * 6), x7(w), tol, L"lane 6 wraps", LINE_INFO()
            );
            Assert::AreEqual(
                wrapToVisible(static_cast<Float>(740) + DELTA_LAMBDA * 7), x8(w), tol, L"lane 7 wraps", LINE_INFO()
            );
        }

        TEST_METHOD(allSpectralLanesInVisibleRange)
        {
            const auto testLambdas = floatArray({380.0, 429.99, 500.0, 730.0, 779.0});
            for (const auto lambda : testLambdas)
            {
                const auto w = wavelengthsAt(lambda);
                const Float lanes[] = {x1(w), x2(w), x3(w), x4(w), x5(w), x6(w), x7(w), x8(w)};
                for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
                {
                    Assert::IsTrue(lanes[i] >= static_cast<Float>(380), L"lane >= 380", LINE_INFO());
                    Assert::IsTrue(lanes[i] < static_cast<Float>(780), L"lane < 780", LINE_INFO());
                }
            }
        }

        TEST_METHOD(spectralSamplesIs8)
        {
            Assert::AreEqual(ASizeT{8}, SPECTRAL_SAMPLES, L"8 spectral samples", LINE_INFO());
        }
    };
}
