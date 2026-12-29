#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>
#include <scenemodel/droplet_heat_share.h>

namespace scenemodel::test
{
    TEST_CLASS (DropletHeatShareTest)
    {
        public
        :
        TEST_METHOD(heatPassesSmallDroplets)
        {
            Assert::AreEqual(Zero<Float>(), dropletHeatShare(Zero<Float>()), L"none", LINE_INFO());
            auto before = Zero<Float>();
            for (const auto diameter : raytracer::floatArray({0.01, 0.1, 1.0, 5.0, 10.0, 20.0}))
            {
                const auto share = dropletHeatShare(diameter);
                Assert::IsTrue(share > before, L"more the larger", LINE_INFO());
                before = share;
            }
            Assert::IsTrue(dropletHeatShare(One<Float>()) < static_cast<Float>(0.05), L"haze", LINE_INFO());
            Assert::AreEqual(Half<Float>(), dropletHeatShare(static_cast<Float>(10)), static_cast<Float>(0.05),
                             L"thin fog", LINE_INFO());
        }

        // A large drop throws its shadow whatever the wavelength
        TEST_METHOD(largeDropsTakeHeatAsLight)
        {
            for (const auto diameter : raytracer::floatArray({40.0, 100.0, 1000.0, 1e5}))
            {
                Assert::AreEqual(One<Float>(), dropletHeatShare(diameter), static_cast<Float>(0.2), L"all of it",
                                 LINE_INFO());
            }
        }
    };
}
