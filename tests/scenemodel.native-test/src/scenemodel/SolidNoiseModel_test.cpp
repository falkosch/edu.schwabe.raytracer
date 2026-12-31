#include "scenemodel_tests.h"

namespace scenemodel::test
{
    TEST_CLASS (SolidNoiseModelTest)
    {
        // A noise away from the defaults
        static SolidNoiseModel given()
        {
            SolidNoiseModel noise;
            noise.size = Float3(One<Float>(), Two<Float>(), Half<Float>());
            noise.shape = raytracer::NoiseShape::Ridged;
            noise.octaves = 6;
            noise.detail = static_cast<Float>(0.7);
            noise.seed = 12;
            noise.tubeRadius = Half<Float>();
            return noise;
        }

        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const auto noise = given();
            const auto copy = noise;
            Assert::IsTrue(noise == copy, L"equal", LINE_INFO());
            Assert::IsFalse(noise != copy, L"not unequal", LINE_INFO());
            Assert::IsFalse(noise == SolidNoiseModel{}, L"not the defaults", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::array<void (*)(SolidNoiseModel&), 9> changes{
                [](SolidNoiseModel& noise) { noise.size = Float3(Two<Float>(), Two<Float>(), Half<Float>()); },
                [](SolidNoiseModel& noise) { noise.size = Float3(One<Float>(), One<Float>(), Half<Float>()); },
                [](SolidNoiseModel& noise) { noise.size = Float3(One<Float>(), Two<Float>(), One<Float>()); },
                [](SolidNoiseModel& noise) { noise.shape = raytracer::NoiseShape::Smooth; },
                [](SolidNoiseModel& noise) { noise.octaves = 5; },
                [](SolidNoiseModel& noise) { noise.detail = Zero<Float>(); },
                [](SolidNoiseModel& noise) { noise.seed = 13; },
                [](SolidNoiseModel& noise) { noise.tubeRadius = One<Float>(); },
                [](SolidNoiseModel& noise) { noise.tubeRadius.reset(); },
            };
            for (const auto change : changes)
            {
                auto changed = given();
                change(changed);
                Assert::IsTrue(changed != given(), L"another noise", LINE_INFO());
                Assert::IsTrue(
                    ChannelModel::solidNoiseOf(changed) != ChannelModel::solidNoiseOf(given()), L"another channel",
                    LINE_INFO()
                );
            }
        }
    };
}
