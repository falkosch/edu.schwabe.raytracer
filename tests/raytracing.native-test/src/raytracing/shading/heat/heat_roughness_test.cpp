#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/heat_roughness.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS (HeatRoughnessTest)
    {
        public
        :
        // Smoother than to the eye, the more the smoother the surface is, and in the same order
        TEST_METHOD(heatSeesSurfacesSmoother)
        {
            Assert::AreEqual(Zero<Float>(), heatRoughness(Zero<Float>()), L"a mirror stays one", LINE_INFO());
            auto before = Zero<Float>();
            auto shareBefore = Zero<Float>();
            for (const auto roughness : floatArray({0.05, 0.1, 0.2, 0.4, 0.7, 1.0}))
            {
                const auto heat = heatRoughness(roughness);
                Assert::IsTrue(heat > before, L"rougher stays rougher", LINE_INFO());
                Assert::IsTrue(heat <= roughness, L"not rougher than to the eye", LINE_INFO());
                Assert::IsTrue(heat / roughness >= shareBefore, L"the smooth ones by more", LINE_INFO());
                before = heat;
                shareBefore = heat / roughness;
            }
            Assert::IsTrue(
                heatRoughness(static_cast<Float>(0.1)) < static_cast<Float>(0.05), L"brushed metal mirrors", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), heatRoughness(One<Float>()), static_cast<Float>(1e-6), L"plaster scatters", LINE_INFO()
            );
        }
    };
}
