#include "raytracing_tests.h"

#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/caustics/bends_light.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS(BendsLightTest)
    {
        // The outer normal of the far face of a prism of the angle (radians) whose near face looks up
        [[nodiscard]] static Float4 farNormal(const double angle)
        {
            return Float4(
                static_cast<Float>(std::sin(angle)), static_cast<Float>(-std::cos(angle)), Zero<Float>(), Zero<Float>()
            );
        }

        [[nodiscard]] static Float4 etaOf(const Float index)
        {
            return RefractionIndices::refractionEta(RefractionIndices::Vacuum, index);
        }

    public:
        TEST_METHOD(parallelFacesDontBend)
        {
            Assert::IsFalse(bendsLight(OneY<Float4>(), farNormal(0.0), etaOf(static_cast<Float>(2.4))));
        }

        TEST_METHOD(aPrismBendsByItsAngleAndItsIndex)
        {
            // glass of the index 1.5 turns light by half the prism's angle, about
            const auto glass = etaOf(static_cast<Float>(1.5));
            const auto least = static_cast<double>(leastBend());
            Assert::IsFalse(bendsLight(OneY<Float4>(), farNormal(least), glass), L"half the least bend", LINE_INFO());
            Assert::IsTrue(bendsLight(OneY<Float4>(), farNormal(4.0 * least), glass), L"a prism", LINE_INFO());
            Assert::IsTrue(bendsLight(OneY<Float4>(), OneX<Float4>(), glass), L"faces at a right angle", LINE_INFO());
        }

        TEST_METHOD(airDoesntBend)
        {
            Assert::IsFalse(bendsLight(OneY<Float4>(), OneX<Float4>(), etaOf(RefractionIndices::Vacuum)));
        }
    };
}
