#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include "raytracing/shading/spectral/table_lookup.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    // 5 entries on the grid 400, 410, ..., 440nm
    static constexpr auto TABLE = floatArray({1, 3, 7, 2, 4});
    static constexpr auto TABLE_MIN = static_cast<Float>(400);
    static constexpr auto TABLE_STEP = static_cast<Float>(10);
    static constexpr ASizeT TABLE_SIZE = 5;

    static Float8 lookup(const Float8& wavelengths)
    {
        return lookupTable(TABLE.data(), tableCoordinates(wavelengths, TABLE_MIN, TABLE_STEP, TABLE_SIZE));
    }

    TEST_CLASS (TableLookupTest)
    {
        public
        :
        TEST_METHOD(returnsTableEntriesAtGridPoints)
        {
            const auto result = lookup(
                Float8{
                    static_cast<Float>(400), static_cast<Float>(410), static_cast<Float>(420), static_cast<Float>(430),
                    static_cast<Float>(440), static_cast<Float>(400), static_cast<Float>(410), static_cast<Float>(420)
                }
            );
            Assert::AreEqual(One<Float>(), x1(result), static_cast<Float>(1e-6), L"400nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), x2(result), static_cast<Float>(1e-6), L"410nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(7), x3(result), static_cast<Float>(1e-6), L"420nm", LINE_INFO());
            Assert::AreEqual(Two<Float>(), x4(result), static_cast<Float>(1e-6), L"430nm", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(4), x5(result), static_cast<Float>(1e-6), L"440nm, the last entry", LINE_INFO()
            );
        }

        TEST_METHOD(interpolatesLinearlyBetweenGridPoints)
        {
            const auto result = lookup(
                Float8{
                    static_cast<Float>(405), static_cast<Float>(412.5), static_cast<Float>(437.5),
                    static_cast<Float>(425), static_cast<Float>(405), static_cast<Float>(405), static_cast<Float>(405),
                    static_cast<Float>(405)
                }
            );
            Assert::AreEqual(
                Two<Float>(), x1(result), static_cast<Float>(1e-5), L"halfway between 1 and 3", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(4), x2(result), static_cast<Float>(1e-5), L"a quarter from 3 to 7", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3.5), x3(result), static_cast<Float>(1e-5), L"three quarters from 2 to 4",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(4.5), x4(result), static_cast<Float>(1e-5), L"halfway between 7 and 2", LINE_INFO()
            );
        }

        TEST_METHOD(startsAtTheFirstEntryOfAGridWithAnInexactStep)
        {
            // a grid of 31 steps from 380 to 720 nm: a compiler that turns the division by the step into products with
            // its reciprocal may place the first wavelength a rounding error before the first entry
            const volatile auto first = static_cast<Float>(380);
            const auto coordinates = tableCoordinates(
                Float8{first}, static_cast<Float>(380),
                static_cast<Float>((720.0 - 380.0) / 31.0), 32
            );
            Assert::IsTrue(allTrue(coordinates.index == Zero<Float8>()), L"lower index", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), x1(coordinates.fraction), static_cast<Float>(1e-6), L"fraction", LINE_INFO()
            );
        }

        TEST_METHOD(clampsWavelengthsOutsideTheGrid)
        {
            const auto result = lookup(
                Float8{
                    static_cast<Float>(380), static_cast<Float>(399), static_cast<Float>(441), static_cast<Float>(700),
                    static_cast<Float>(400), static_cast<Float>(400), static_cast<Float>(400), static_cast<Float>(400)
                }
            );
            Assert::AreEqual(
                One<Float>(), x1(result), static_cast<Float>(1e-6), L"far below: first entry", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), x2(result), static_cast<Float>(1e-6), L"just below: first entry", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(4), x3(result), static_cast<Float>(1e-6), L"just above: last entry", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(4), x4(result), static_cast<Float>(1e-6), L"far above: last entry", LINE_INFO()
            );
        }
    };
}
