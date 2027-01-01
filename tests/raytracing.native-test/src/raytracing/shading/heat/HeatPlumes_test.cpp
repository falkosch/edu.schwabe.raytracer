#include "raytracing_tests.h"

#include <raytracing/shading/heat/HeatPlumes.h>

#include <vectorization.h>

#include <array>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS (HeatPlumesTest)
    {
        public
        :
        static constexpr auto Air = static_cast<Float>(293.15);

        // A candle's 40 watts at the origin
        static HeatPlume candle()
        {
            HeatPlume plume;
            plume.power = static_cast<Float>(40);
            return plume;
        }

        static Float4 at(const double across, const double height)
        {
            return Float4(static_cast<Float>(across), static_cast<Float>(height), Zero<Float>(), One<Float>());
        }

        static Float excessAt(const HeatPlumes& plumes, const Float4& point)
        {
            auto excess = Zero<Float>();
            for (auto block = Zero<ASizeT>(); block < plumes.blockCount(); ++block)
            {
                excess += horizontalSum(plumes.at(block, point).excess);
            }
            return excess;
        }

        // Heskestad: 9.1 (T / (g cp^2 rho^2))^(1/3) Q^(2/3) z^(-5/3), 0.25 Q^(2/3) z^(-5/3) in air of 20 degrees,
        // above an origin 0.083 (Q / kW)^(2/5) = 0.023 m above the source
        TEST_METHOD(theAirAboveACandleIsWarmAndRises)
        {
            const std::array sources{candle()};
            const HeatPlumes plumes(sources, Air, One<Float>());
            Assert::AreEqual(One<ASizeT>(), plumes.size(), L"one", LINE_INFO());
            const auto air = plumes.at(Zero<ASizeT>(), at(0, 0.5));
            Assert::AreEqual(static_cast<Float>(10.0), x1(air.excess), static_cast<Float>(0.3), L"kelvins", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.45), x1(air.speed), static_cast<Float>(0.03), L"m/s", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), horizontalSum(air.excess) - x1(air.excess), L"the others none", LINE_INFO());
            const auto higher = excessAt(plumes, at(0, 1));
            Assert::AreEqual(static_cast<Float>(3.0), higher, static_cast<Float>(0.2), L"less higher up", LINE_INFO());
        }

        TEST_METHOD(itFallsOffToTheSides)
        {
            const std::array sources{candle()};
            const HeatPlumes plumes(sources, Air, One<Float>());
            const auto axis = excessAt(plumes, at(0, 1));
            // half at 0.12 sqrt(T0 / T) z
            const auto halfWidth =
                static_cast<Float>(0.12) * std::sqrt(One<Float>() + axis / Air) * static_cast<Float>(1 - 0.0229);
            Assert::AreEqual(
                Half<Float>() * axis, excessAt(plumes, Float4(halfWidth, One<Float>(), Zero<Float>(), One<Float>())),
                static_cast<Float>(0.02) * axis, L"half", LINE_INFO()
            );
            // (five half widths out: a millionth of a kelvin at most, and beyond a flame's reach none)
            Assert::IsTrue(excessAt(plumes, at(0.6, 1)) < static_cast<Float>(1e-6), L"hardly any beside it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), excessAt(plumes, at(1.2, 1)), L"none far beside it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), excessAt(plumes, at(0, -0.5)), L"none below it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), excessAt(plumes, at(0.3, 0)), L"none beside it", LINE_INFO());
        }

        TEST_METHOD(itIsAtMostAsWarmAsItsSource)
        {
            auto heater = candle();
            heater.power = static_cast<Float>(500);
            heater.diameter = One<Float>();
            heater.excess = static_cast<Float>(3);
            const std::array sources{heater};
            const HeatPlumes plumes(sources, Air, One<Float>());
            Assert::AreEqual(static_cast<Float>(3), excessAt(plumes, at(0, 0.05)), L"its own", LINE_INFO());
            // (the origin of a wide source lies below it: -D / 0.48 + 0.083 (Q / kW)^(2/5) = -2.02 m)
            Assert::AreEqual(
                static_cast<Float>(0.2492 * 62.996 / 6.31), excessAt(plumes, at(0, 1)), static_cast<Float>(0.15),
                L"above it", LINE_INFO()
            );
            // half of it at half its radius: as wide as it is
            Assert::AreEqual(
                static_cast<Float>(1.5), excessAt(plumes, at(0.25, 0.05)), static_cast<Float>(0.15), L"to its sides",
                LINE_INFO()
            );
        }

        TEST_METHOD(aHotPlumeFadesOutBeforeItEnds)
        {
            // a flame's plume is wider than one of the air's temperature: where it is cut off it has faded too
            auto flame = candle();
            flame.excess = static_cast<Float>(900);
            const std::array sources{flame};
            const HeatPlumes plumes(sources, Air, One<Float>());
            for (const auto height : {0.03, 0.05, 0.1, 0.3})
            {
                const auto axis = excessAt(plumes, at(0, height));
                auto last = axis;
                auto largestStep = Zero<Float>();
                for (auto step = 1; step <= 4000; ++step)
                {
                    const auto excess = excessAt(plumes, at(height * step / 2000.0, height));
                    largestStep = max(largestStep, last - excess);
                    last = excess;
                }
                Assert::AreEqual(Zero<Float>(), last, L"none far from the axis", LINE_INFO());
                Assert::IsTrue(largestStep < static_cast<Float>(0.005) * axis, L"no step at its end", LINE_INFO());
            }
        }

        TEST_METHOD(aPointsPlumeHasAWidthBelowItsOrigin)
        {
            // a candle's virtual origin lies 0.023 m above it: beside the axis there and below there is warm air too
            const std::array sources{candle()};
            const HeatPlumes plumes(sources, Air, One<Float>());
            Assert::IsTrue(excessAt(plumes, at(0.005, 0.024)) > One<Float>(), L"just above the origin", LINE_INFO());
            Assert::IsTrue(excessAt(plumes, at(0.005, 0.01)) > One<Float>(), L"below it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), excessAt(plumes, at(0.005, -0.01)), L"none below the source", LINE_INFO());
        }

        TEST_METHOD(theScenesUnitsCount)
        {
            const std::array sources{candle()};
            const HeatPlumes meters(sources, Air, One<Float>());
            const HeatPlumes centimeters(sources, Air, static_cast<Float>(100));
            Assert::AreEqual(
                excessAt(meters, at(0.05, 0.5)), excessAt(centimeters, at(5, 50)), static_cast<Float>(1e-3), L"the same",
                LINE_INFO()
            );
        }

        TEST_METHOD(manyPlumesAddUpInBlocks)
        {
            std::vector<HeatPlume> sources;
            for (auto index = 0; index < 11; ++index)
            {
                auto plume = candle();
                plume.top = Float4(static_cast<Float>(10 * index), Zero<Float>(), Zero<Float>(), One<Float>());
                plume.source = plume.top;
                sources.push_back(plume);
            }
            // one without power in between counts for nothing
            sources[3].power = Zero<Float>();
            const HeatPlumes plumes(sources, Air, One<Float>());
            Assert::AreEqual(ASizeT{10}, plumes.size(), L"those with power", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, plumes.blockCount(), L"8 each", LINE_INFO());
            const auto one = excessAt(plumes, at(0, 0.5));
            Assert::AreEqual(one, excessAt(plumes, at(100, 0.5)), static_cast<Float>(1e-3), L"the last's", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), excessAt(plumes, at(30, 0.5)), L"the one without", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100), x(plumes.source(ASizeT{9})), L"its source", LINE_INFO());
        }
    };
}
