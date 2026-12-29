#include "raytracing_tests.h"

#include <raytracing/shading/color/automatic_gain.h>

#include <vectorization.h>

#include <limits>
#include <vector>

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS (AutomaticGainTest)
    {
        public
        :
        static Float4 grey(const Float value)
        {
            return zeroW(Float4(value));
        }

        TEST_METHOD(anEvenImageBecomesWhite)
        {
            const std::vector<Float4> image(1000, grey(static_cast<Float>(0.004)));
            Assert::AreEqual(
                static_cast<Float>(250), automaticGain(image.data(), image.size()), static_cast<Float>(0.1), L"gain",
                LINE_INFO()
            );
        }

        // A few pixels much brighter, a lamp's, or no numbers, don't count
        TEST_METHOD(fewBrightPixelsDontCount)
        {
            std::vector<Float4> image(1000, grey(Half<Float>()));
            for (auto index = Zero<ASizeT>(); index < ASizeT{5}; ++index)
            {
                image[index * 200] = grey(static_cast<Float>(1000));
            }
            image[17] = grey(std::numeric_limits<Float>::quiet_NaN());
            image[18] = grey(std::numeric_limits<Float>::infinity());
            Assert::AreEqual(
                Two<Float>(), automaticGain(image.data(), image.size()), static_cast<Float>(1e-3), L"by the others",
                LINE_INFO()
            );
        }

        TEST_METHOD(imagesWithoutLightStayAsTheyAre)
        {
            const std::vector<Float4> image(100, Zero<Float4>());
            Assert::AreEqual(One<Float>(), automaticGain(image.data(), image.size()), L"black", LINE_INFO());
            Assert::AreEqual(One<Float>(), automaticGain(nullptr, Zero<ASizeT>()), L"none", LINE_INFO());
        }

        // An image of more pixels than it takes: every few of them, over all of it
        TEST_METHOD(largeImagesCountAllOver)
        {
            std::vector<Float4> image(ASizeT{4} * MostGainSamples + ASizeT{3}, grey(Half<Float>()));
            std::fill(image.end() - 20000, image.end(), grey(static_cast<Float>(4)));
            Assert::AreEqual(
                static_cast<Float>(0.25), automaticGain(image.data(), image.size()), static_cast<Float>(1e-4),
                L"7 % of it are brighter", LINE_INFO()
            );
        }
    };
}
