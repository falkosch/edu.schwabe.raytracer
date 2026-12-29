#include "raytracing_tests.h"

#include <raytracing/shading/device/device_image.h>

#include <vectorization.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        constexpr ASizeT Width = 150;
        constexpr ASizeT Height = 100;

        [[nodiscard]] std::vector<Float4> even(const Float signal)
        {
            // (w, a hit's reach, isn't the image's)
            return std::vector(Width * Height, Float4(signal, signal, signal, static_cast<Float>(42)));
        }

        [[nodiscard]] std::vector<Float4>
        seen(const std::vector<Float4>& image, const DeviceLook& look, const UInt_32 seed = 1)
        {
            std::vector<Float4> shown(image.size());
            deviceImage(image.data(), shown.data(), Size2(Width, Height), look, seed);
            return shown;
        }

        [[nodiscard]] double deviation(const std::vector<Float4>& image, const double mean)
        {
            auto squares = 0.0;
            for (const auto& pixel : image)
            {
                squares += std::pow(static_cast<double>(y(pixel)) - mean, 2);
            }
            return std::sqrt(squares / static_cast<double>(image.size()));
        }

        [[nodiscard]] bool same(const std::vector<Float4>& a, const std::vector<Float4>& b)
        {
            return std::ranges::equal(a, b, [](const Float4& p, const Float4& q) { return allTrue(p == q); });
        }
    }

    TEST_CLASS(DeviceImageTest)
    {
    public:
        TEST_METHOD(aPerfectDeviceShowsTheSensorsImage)
        {
            auto image = even(Half<Float>());
            for (auto index = Zero<ASizeT>(); index < image.size(); ++index)
            {
                image[index] = Float4(
                    static_cast<Float>(index), static_cast<Float>(index), static_cast<Float>(index), One<Float>()
                );
            }
            Assert::IsTrue(same(image, seen(image, {})), L"as it was", LINE_INFO());
        }

        // The fewer electrons, the more the image flickers: by the root of their number
        TEST_METHOD(lightComesInFlashes)
        {
            constexpr auto Signal = static_cast<Float>(0.5);
            DeviceLook look;
            // 50 per pixel at a signal of a half
            look.electrons = static_cast<Float>(100 * Height * Height);
            const auto shown = seen(even(Signal), look);
            Assert::AreEqual(0.5 / std::sqrt(50.0), deviation(shown, 0.5), 0.003, L"50 electrons", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(42), w(shown.front()), L"w stays", LINE_INFO());
            Assert::IsTrue(same(shown, seen(even(Signal), look)), L"the same for a seed", LINE_INFO());
            Assert::IsFalse(same(shown, seen(even(Signal), look, 2)), L"another seed's", LINE_INFO());
        }

        // A detector of the image's size has its noise in every pixel, a finer one's evens out within them
        TEST_METHOD(theDetectorHasNoise)
        {
            DeviceLook look;
            look.noise = static_cast<Float>(0.1);
            look.detectorPixels = static_cast<Float>(Width);
            Assert::AreEqual(0.1, deviation(seen(even(One<Float>()), look), 1.0), 0.003, L"each", LINE_INFO());
            look.detectorPixels = static_cast<Float>(4 * Width);
            Assert::AreEqual(0.025, deviation(seen(even(One<Float>()), look), 1.0), 0.001, L"16 each", LINE_INFO());
        }

        TEST_METHOD(aCoarseDetectorTakesMeans)
        {
            // stripes two pixels wide, of which a detector's pixel sees 5 wide ones whole
            auto image = even(Zero<Float>());
            for (auto index = Zero<ASizeT>(); index < image.size(); ++index)
            {
                image[index] = Float4(index % Width % 10 < 5 ? Two<Float>() : Zero<Float>());
            }
            DeviceLook look;
            look.detectorPixels = static_cast<Float>(15);
            for (const auto& pixel : seen(image, look))
            {
                Assert::AreEqual(One<Float>(), y(pixel), static_cast<Float>(1e-5), L"their mean", LINE_INFO());
            }
        }

        TEST_METHOD(theWindowIsRound)
        {
            DeviceLook look;
            look.roundWindow = true;
            const auto shown = seen(even(One<Float>()), look);
            const auto at = [&](const ASizeT column, const ASizeT row) { return y(shown[row * Width + column]); };
            Assert::AreEqual(One<Float>(), at(Width / 2, Height / 2), L"the middle", LINE_INFO());
            Assert::AreEqual(One<Float>(), at(Width / 2, One<ASizeT>()), L"the top", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), at(Zero<ASizeT>(), Height / 2), L"the side", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), at(static_cast<ASizeT>(30), One<ASizeT>()), L"the corner", LINE_INFO());
        }

        TEST_METHOD(aPointBlursAndHasAHalo)
        {
            auto image = even(Zero<Float>());
            const auto middle = Height / 2 * Width + Width / 2;
            image[middle] = Float4(static_cast<Float>(100));
            DeviceLook look;
            look.lensBlur = static_cast<Float>(0.01);
            look.haloRadius = static_cast<Float>(0.2);
            look.haloShare = static_cast<Float>(0.2);
            const auto shown = seen(image, look);
            auto sum = Zero<Float>();
            for (const auto& pixel : shown)
            {
                sum += y(pixel);
            }
            Assert::AreEqual(static_cast<Float>(100), sum, static_cast<Float>(0.01), L"all of it", LINE_INFO());
            Assert::IsTrue(y(shown[middle + 15]) > Zero<Float>(), L"the halo", LINE_INFO());
            // (what the convolution's additions round to)
            Assert::AreEqual(Zero<Float>(), y(shown[middle + 25]), static_cast<Float>(1e-5), L"its end", LINE_INFO());
        }
    };
}
