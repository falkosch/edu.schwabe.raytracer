#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/spectral/TabulatedSpectrum.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS(TabulatedSpectrumTest)
    {
    public:
        TEST_METHOD(isLinearBetweenItsValuesAndHeldAtItsEnds)
        {
            const auto spectrum = TabulatedSpectrum{static_cast<Float>(400), static_cast<Float>(10), {1, 3, 2}};
            const auto seen = spectrum.at(Float8(300, 400, 405, 410, 415, 420, 421, 900));
            const auto expected = floatArray({1, 1, 2, 3, 2.5, 2, 2, 2});
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(expected[lane], seen[lane], static_cast<Float>(1e-5), L"at a wavelength", LINE_INFO());
            }
        }

        TEST_METHOD(ofOneValueIsTheSameEverywhereAndOfNoneBlack)
        {
            const auto wavelengths = Float8(300, 400, 405, 410, 415, 420, 421, 900);
            const auto one = TabulatedSpectrum{static_cast<Float>(400), static_cast<Float>(10), {Two<Float>()}};
            Assert::IsTrue(allTrue(one.at(wavelengths) == Two<Float8>()), L"one value", LINE_INFO());
            const auto none = TabulatedSpectrum{static_cast<Float>(400), static_cast<Float>(10), {}};
            Assert::IsTrue(allTrue(none.at(wavelengths) == Zero<Float8>()), L"no value", LINE_INFO());
        }
    };
}
