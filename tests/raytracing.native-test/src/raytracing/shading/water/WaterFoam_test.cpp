#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/water/WaterFoam.h>

#include <memory>

namespace raytracer::test
{
    TEST_CLASS(WaterFoamTest)
    {
        static WaterFoam foamUnder(const Float wind, const Float unitsPerMeter = One<Float>())
        {
            WaveConditions conditions;
            conditions.wind = wind;
            conditions.unitsPerMeter = unitsPerMeter;
            return WaterFoam(std::make_shared<const WaterWaves>(conditions), wind);
        }

        // The mean coverage of places all over the sea, seen by rays of the width
        static Float meanOf(const WaterFoam& foam, const Float width, const int places = 40000)
        {
            auto sum = Zero<Float>();
            for (auto index = 0; index < places; ++index)
            {
                const auto x = static_cast<Float>(1.37) * static_cast<Float>(index % 997);
                const auto z = static_cast<Float>(2.11) * static_cast<Float>(index % 1009);
                sum += foam.coverageAt(Float4(x, Zero<Float>(), z, One<Float>()), width);
            }
            return sum / static_cast<Float>(places);
        }

    public:
        // As much of the sea as the measurements say, close by and from afar
        TEST_METHOD(itCoversAsMuchAsTheWindSays)
        {
            for (const auto wind : floatArray({9, 13, 18}))
            {
                const auto foam = foamUnder(wind);
                const auto expected = static_cast<Float>(WaterFoam::coverageUnder(static_cast<double>(wind)));
                for (const auto width : floatArray({0.01, 0.5, 5, 300}))
                {
                    const auto mean = meanOf(foam, width);
                    Assert::IsTrue(
                        mean > static_cast<Float>(0.4) * expected && mean < static_cast<Float>(2) * expected,
                        (std::to_wstring(wind) + L" m/s, " + std::to_wstring(width) + L" wide: "
                         + std::to_wstring(mean) + L" for " + std::to_wstring(expected)).c_str(), LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(noneUnderABreeze)
        {
            const auto foam = foamUnder(static_cast<Float>(3.5));
            Assert::IsFalse(foam.any(), L"none", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), meanOf(foam, Zero<Float>(), 100), L"nowhere", LINE_INFO());
            // a pond is too small for waves that foam
            WaveConditions pond;
            pond.wind = static_cast<Float>(8);
            pond.fetch = static_cast<Float>(2);
            Assert::IsFalse(WaterFoam(std::make_shared<const WaterWaves>(pond), pond.wind).any(), L"a pond",
                            LINE_INFO());
        }

        // Close by it is there or not, for the most part
        TEST_METHOD(itHasShapes)
        {
            const auto foam = foamUnder(static_cast<Float>(15));
            auto whole = 0;
            auto some = 0;
            for (auto index = 0; index < 40000; ++index)
            {
                const auto place = Float4(
                    static_cast<Float>(0.71) * static_cast<Float>(index % 997), Zero<Float>(),
                    static_cast<Float>(1.31) * static_cast<Float>(index % 1009), One<Float>()
                );
                const auto coverage = foam.coverageAt(place, static_cast<Float>(0.005));
                Assert::IsTrue(coverage >= Zero<Float>() && coverage <= One<Float>(), L"a share", LINE_INFO());
                whole += static_cast<int>(coverage > static_cast<Float>(0.9));
                some += static_cast<int>(coverage > static_cast<Float>(0.1));
            }
            Assert::IsTrue(whole * 4 > some && some < 40000 / 8, (std::to_wstring(whole) + L" of "
                                                                 + std::to_wstring(some)).c_str(), LINE_INFO());
        }

        TEST_METHOD(aSceneInCentimetresHasTheSame)
        {
            const auto metres = foamUnder(static_cast<Float>(14));
            const auto centimetres = foamUnder(static_cast<Float>(14), static_cast<Float>(100));
            for (auto index = 0; index < 500; ++index)
            {
                const auto x = static_cast<Float>(0.9 * index);
                const auto z = static_cast<Float>(-1.7 * index);
                Assert::AreEqual(
                    metres.coverageAt(Float4(x, Zero<Float>(), z, One<Float>()), static_cast<Float>(0.05)),
                    centimetres.coverageAt(
                        Float4(static_cast<Float>(100) * x, Zero<Float>(), static_cast<Float>(100) * z, One<Float>()),
                        static_cast<Float>(5)
                    ), static_cast<Float>(0.02), L"the same", LINE_INFO()
                );
            }
        }
    };
}
