#include "raytracing_tests.h"

#include <raytracing/shading/spectral/WavelengthRange.h>
#include <raytracing/shading/spectral/blackbody_share.h>

#include <vectorization.h>

namespace raytracer::test
{
    using namespace spectral;

    TEST_CLASS (BlackbodyShareTest)
    {
        public
        :
        static WavelengthRange rangeOf(const double start, const double width)
        {
            WavelengthRange range;
            range.first = static_cast<Float>(start);
            range.width = static_cast<Float>(width);
            return range;
        }

        // The tables of the blackbody fractions F(0 to lambda T), such as Incropera's: 0.2501 at 2898, 0.5 at 4107 and
        // 0.7378 at 6000 um K
        TEST_METHOD(followsTheTablesOfBlackbodyFractions)
        {
            constexpr auto Tolerance = static_cast<Float>(0.002);
            constexpr auto Kelvin = static_cast<Float>(1000);
            Assert::AreEqual(static_cast<Float>(0.5 - 0.2501), blackbodyShare(Kelvin, rangeOf(2898, 4107 - 2898)),
                             Tolerance, L"Wien's peak to the median", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.7378 - 0.5), blackbodyShare(Kelvin, rangeOf(4107, 6000 - 4107)),
                             Tolerance, L"beyond it", LINE_INFO());
        }

        // A light bulb sends most of its heat beyond the visible, the sun half
        TEST_METHOD(whatIsHotterShinesMoreVisibly)
        {
            const WavelengthRange visible;
            const auto bulb = blackbodyShare(static_cast<Float>(2856), visible);
            const auto sun = blackbodyShare(static_cast<Float>(5772), visible);
            Assert::IsTrue(bulb > static_cast<Float>(0.08) && bulb < static_cast<Float>(0.12), L"a tenth", LINE_INFO());
            Assert::IsTrue(sun > static_cast<Float>(0.44) && sun < static_cast<Float>(0.52), L"half", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), blackbodyShare(Zero<Float>(), visible), L"nothing at 0 K", LINE_INFO());
        }
    };
}
