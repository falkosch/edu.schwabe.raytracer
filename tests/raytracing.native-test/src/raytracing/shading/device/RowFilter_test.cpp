#include "raytracing_tests.h"

#include <raytracing/shading/device/RowFilter.h>

#include <vectorization.h>

#include <cmath>

namespace raytracer::test
{
    namespace
    {
        constexpr ASizeT Rows = 40;

        [[nodiscard]] SignalPlane columnOf(const auto& valueAt)
        {
            SignalPlane plane(One<ASizeT>(), Rows);
            for (auto row = Zero<ASizeT>(); row < Rows; ++row)
            {
                *plane.row(row) = Float8(valueAt(static_cast<Float>(row)));
            }
            return plane;
        }
    }

    TEST_CLASS(RowFilterTest)
    {
    public:
        TEST_METHOD(aBlurSpreadsAPointByItsDeviation)
        {
            constexpr auto Deviation = static_cast<Float>(2.5);
            constexpr auto Middle = static_cast<Float>(20);
            const auto blurred = RowFilter::blur(Rows, Deviation)(
                columnOf([](const Float row) { return row == Middle ? One<Float>() : Zero<Float>(); })
            );
            auto sum = Zero<Float>();
            auto squares = Zero<Float>();
            for (auto row = Zero<ASizeT>(); row < Rows; ++row)
            {
                const auto value = x1(*blurred.row(row));
                const auto distance = static_cast<Float>(row) - Middle;
                sum += value;
                squares += value * distance * distance;
            }
            Assert::AreEqual(One<Float>(), sum, static_cast<Float>(1e-5), L"all of it", LINE_INFO());
            Assert::AreEqual(Deviation, std::sqrt(squares), static_cast<Float>(0.05), L"deviation", LINE_INFO());
        }

        TEST_METHOD(everyFilterKeepsWhatIsTheSameEverywhere)
        {
            const auto even = columnOf([](Float) { return static_cast<Float>(3); });
            for (const auto& filter : {
                     RowFilter::blur(Rows, static_cast<Float>(4)), RowFilter::average(Rows, static_cast<ASizeT>(17)),
                     RowFilter::interpolate(Rows, static_cast<ASizeT>(93)), RowFilter::average(Rows, Rows)
                 })
            {
                const auto filtered = filter(even);
                for (auto row = Zero<ASizeT>(); row < filtered.getHeight(); ++row)
                {
                    Assert::AreEqual(
                        static_cast<Float>(3), x1(*filtered.row(row)), static_cast<Float>(1e-5), L"even", LINE_INFO()
                    );
                }
            }
        }

        // Fewer rows are the means of those they cover, and as many again linear between their middles
        TEST_METHOD(fewerRowsAndMoreAgainKeepASlope)
        {
            constexpr ASizeT Fewer = 16;
            const auto fewer = RowFilter::average(Rows, Fewer)(columnOf([](const Float row) { return row; }));
            Assert::AreEqual(Fewer, fewer.getHeight(), L"rows", LINE_INFO());
            // each covers 2.5: the first the rows 0 and 1 and half of 2
            Assert::AreEqual(static_cast<Float>(0.8), x1(*fewer.row(0)), static_cast<Float>(1e-5), L"0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3.2), x1(*fewer.row(1)), static_cast<Float>(1e-5), L"1", LINE_INFO());
            const auto again = RowFilter::interpolate(Fewer, Rows)(fewer);
            for (auto row = static_cast<ASizeT>(2); row + static_cast<ASizeT>(2) < Rows; ++row)
            {
                Assert::AreEqual(
                    static_cast<Float>(row), x1(*again.row(row)), static_cast<Float>(0.11), L"between", LINE_INFO()
                );
            }
        }
    };
}
