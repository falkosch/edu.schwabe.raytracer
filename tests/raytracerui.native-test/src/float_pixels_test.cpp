#include "raytracerui_tests.h"

#include <float_pixels.h>

#include <concepts>
#include <memory>
#include <vector>

namespace raytracerui::test
{
    namespace
    {
        // 3 x 2 pixels, each channel a value of its own with a fraction that single precision holds
        std::unique_ptr<raytracer::HDRImage> numberedImage()
        {
            auto image = std::make_unique<raytracer::HDRImage>(Size2(3, 2));
            for (auto pixel = 0; pixel < 6; ++pixel)
            {
                const auto base = static_cast<Float>(pixel);
                image->getData()[pixel] = Float4{
                    base + static_cast<Float>(0.125), base + static_cast<Float>(0.25), base + static_cast<Float>(0.5),
                    One<Float>()
                };
            }
            return image;
        }

        void assertPixel(const Float_32* const pixels, const int pixel, const wchar_t* const what)
        {
            const auto base = static_cast<Float_32>(pixel);
            Assert::AreEqual(base + 0.125f, pixels[0], what, LINE_INFO());
            Assert::AreEqual(base + 0.25f, pixels[1], what, LINE_INFO());
            Assert::AreEqual(base + 0.5f, pixels[2], what, LINE_INFO());
            Assert::AreEqual(1.0f, pixels[3], what, LINE_INFO());
        }
    }

    TEST_CLASS(FloatPixelsTest)
    {
    public:
        TEST_METHOD(givesFourFloatsPerPixel)
        {
            // what glTexImage2D reads as GL_RGBA, GL_FLOAT, also where the image's channels are doubles
            const auto image = numberedImage();
            std::vector<Float4_32> buffer;
            const auto* const pixels = floatPixels(*image, 0, 6, buffer);
            for (auto pixel = 0; pixel < 6; ++pixel)
            {
                assertPixel(pixels + 4 * pixel, pixel, L"the pixel's channels, four floats apart");
            }
        }

        TEST_METHOD(startsAtTheFirstPixelAsked)
        {
            // a part of the image: the rows and columns that changed
            const auto image = numberedImage();
            std::vector<Float4_32> buffer;
            const auto* const pixels = floatPixels(*image, 4, 2, buffer);
            assertPixel(pixels, 4, L"the first pixel asked for");
            assertPixel(pixels + 4, 5, L"the one after it");
        }

        TEST_METHOD(copiesOnlyWhereThePixelsAreDoubles)
        {
            const auto image = numberedImage();
            std::vector<Float4_32> buffer;
            const auto* const pixels = floatPixels(*image, 1, 3, buffer);
            if constexpr (std::same_as<Float4, Float4_32>)
            {
                Assert::IsTrue(
                    static_cast<const void*>(pixels) == static_cast<const void*>(image->getData() + 1),
                    L"the image's own pixels", LINE_INFO()
                );
                Assert::IsTrue(buffer.empty(), L"no copy", LINE_INFO());
            }
            else
            {
                Assert::AreEqual(size_t{3}, buffer.size(), L"the pixels asked for, narrowed", LINE_INFO());
                Assert::IsTrue(
                    static_cast<const void*>(pixels) == static_cast<const void*>(buffer.data()), L"in the buffer",
                    LINE_INFO()
                );
            }
        }
    };
}
