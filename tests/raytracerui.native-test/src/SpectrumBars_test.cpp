#include "raytracerui_tests.h"

#include <SpectrumBars.h>

namespace raytracerui::test
{
    namespace
    {
        SpectrumTable table(const Float first, const Float step, const ASizeT count)
        {
            return SpectrumTable{{}, first, step, std::vector<Float>(count, Half<Float>())};
        }
    }

    TEST_CLASS (SpectrumBarsTest)
    {
        public
        :
        // A measured table from 360 to 830 nm every 5 nm over 400 pixels: its values from 380 to 780 nm a bar each,
        // a pixel per nm, the ends' bars half as wide
        TEST_METHOD(aMeasuredTableHasABarPerValueInTheRange)
        {
            const auto bars = SpectrumBars(table(static_cast<Float>(360), static_cast<Float>(5), 95), 100.f, 400.f);
            const auto [begin, end] = bars.range();
            Assert::AreEqual(ASizeT{4}, begin, L"from 380 nm", LINE_INFO());
            Assert::AreEqual(ASizeT{85}, end, L"to 780 nm", LINE_INFO());
            Assert::AreEqual(580.f, bars.wavelengthOf(44), L"a wavelength", LINE_INFO());
            const auto [left, right] = bars.edges(44);
            Assert::AreEqual(297.5f, left, 1e-4f, L"half a step before", LINE_INFO());
            Assert::AreEqual(302.5f, right, 1e-4f, L"half a step after", LINE_INFO());
            Assert::AreEqual(100.f, bars.edges(4).first, 1e-4f, L"the first from the range's start", LINE_INFO());
            Assert::AreEqual(102.5f, bars.edges(4).second, 1e-4f, L"to half a step on", LINE_INFO());
            Assert::AreEqual(500.f, bars.edges(84).second, 1e-4f, L"the last to the range's end", LINE_INFO());
            Assert::AreEqual(ASizeT{44}, bars.at(301.f), L"the bar under a position", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, bars.at(0.f), L"the first before the range", LINE_INFO());
            Assert::AreEqual(ASizeT{84}, bars.at(900.f), L"the last after it", LINE_INFO());
        }

        // A coarse table within the range: its ends' bars reach to the range's ends (it holds its values beyond)
        TEST_METHOD(aTableWithinTheRangeReachesItsEnds)
        {
            const auto bars = SpectrumBars(table(static_cast<Float>(400), static_cast<Float>(100), 4), 0.f, 400.f);
            Assert::IsTrue(bars.range() == std::pair{ASizeT{0}, ASizeT{4}}, L"every value", LINE_INFO());
            Assert::AreEqual(0.f, bars.edges(0).first, 1e-4f, L"from 380 nm", LINE_INFO());
            Assert::AreEqual(70.f, bars.edges(0).second, 1e-4f, L"to 450 nm", LINE_INFO());
            Assert::AreEqual(270.f, bars.edges(3).first, 1e-4f, L"from 650 nm", LINE_INFO());
            Assert::AreEqual(400.f, bars.edges(3).second, 1e-4f, L"to 780 nm", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, bars.at(130.f), L"510 nm: the value at 500", LINE_INFO());
        }

        // One value, and a table that ends before the range: one bar over all of it
        TEST_METHOD(oneValueIsOneBarOverTheRange)
        {
            for (const auto& single : {table(static_cast<Float>(380), Zero<Float>(), 1),
                                       table(static_cast<Float>(300), static_cast<Float>(50), 2)})
            {
                const auto bars = SpectrumBars(single, 10.f, 200.f);
                const auto [begin, end] = bars.range();
                Assert::AreEqual(ASizeT{1}, end - begin, L"one bar", LINE_INFO());
                Assert::AreEqual(10.f, bars.edges(begin).first, L"from the start", LINE_INFO());
                Assert::AreEqual(210.f, bars.edges(begin).second, L"to the end", LINE_INFO());
                Assert::AreEqual(begin, bars.at(150.f), L"anywhere", LINE_INFO());
            }
            Assert::IsTrue(SpectrumBars(table(static_cast<Float>(380), Zero<Float>(), 0), 0.f, 100.f).range()
                               == std::pair{ASizeT{0}, ASizeT{0}},
                           L"none without values", LINE_INFO());
        }
    };
}
