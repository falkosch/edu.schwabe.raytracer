#include "raytracing_tests.h"

#include <raytracing/FogImage.h>
#include <raytracing/common/float_array.h>

#include <functional>

namespace raytracer::test
{
    TEST_CLASS(FogImageTest)
    {
        static constexpr ASizeT Edge = 24;

        [[nodiscard]] static Float4 rgb(const double r, const double g, const double b)
        {
            return Float4(static_cast<Float>(r), static_cast<Float>(g), static_cast<Float>(b), Zero<Float>());
        }

        // The filtered light on top of a black image, one sample per pixel of the light, the depth and the expected
        // light at (x, y)
        static void filter(
            HDRImage& image, SpectralImage* const spectra, const std::function<Float(int, int)>& light,
            const std::function<Float(int, int)>& depth,
            const std::function<Float(int, int)>& expected = [](int, int) { return One<Float>(); }
        )
        {
            FogImage fog;
            fog.prepare(Size2(Edge, Edge), spectra != nullptr);
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                const auto column = static_cast<int>(index % Edge);
                const auto row = static_cast<int>(index / Edge);
                store(Zero<Float4>(), image.getData() + index);
                fog.clear(index);
                const auto value = light(column, row);
                fog.add(index, zeroW(Float4(value)), Float8(value), expected(column, row), depth(column, row));
            }
            fog.addFiltered(image, spectra);
        }

    public:
        TEST_METHOD(addsTheMeanOfTheSamplesToTheImage)
        {
            FogImage fog;
            fog.prepare(Size2(Edge, Edge), true);
            HDRImage image(Size2(Edge, Edge));
            SpectralImage spectra(Size2(Edge, Edge));
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                store(Float4(Two<Float>()), image.getData() + index);
                spectra[index] = One<Float8>();
                fog.clear(index);
                fog.add(
                    index, rgb(0.1, 0.2, 0.3), Float8(static_cast<Float>(0.2)), One<Float>(), static_cast<Float>(3)
                );
                fog.add(
                    index, rgb(0.3, 0.4, 0.5), Float8(static_cast<Float>(0.6)), One<Float>(), static_cast<Float>(5)
                );
                Assert::IsTrue(
                    allTrue(abs(fog.meanOf(index) - rgb(0.2, 0.3, 0.4)) <= Float4(static_cast<Float>(1e-5))),
                    L"the mean of its samples", LINE_INFO()
                );
            }
            fog.addFiltered(image, &spectra);
            const auto tolerance = static_cast<Float>(1e-5);
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                const auto pixel = Float4(image.getData() + index);
                Assert::IsTrue(
                    allTrue(
                        abs(pixel - (Float4(Two<Float>()) + rgb(0.2, 0.3, 0.4))) <= Float4(tolerance)
                    ),
                    L"an even light stays, up to the edges; w too", LINE_INFO()
                );
                Assert::IsTrue(
                    allTrue(abs(spectra[index] - Float8(static_cast<Float>(1.4))) <= Float8(tolerance)), L"the bins",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(keepsTheLightAndEvensItOut)
        {
            // one bright pixel in the middle: spread, its light and its spectrum the same in all
            HDRImage image(Size2(Edge, Edge));
            SpectralImage spectra(Size2(Edge, Edge));
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                spectra[index] = Zero<Float8>();
            }
            filter(
                image, &spectra,
                [](const int column, const int row)
                {
                    return column == 12 && row == 12 ? One<Float>() : Zero<Float>();
                },
                [](int, int) { return static_cast<Float>(4); }
            );
            auto sum = Zero<Float>();
            auto spectralSum = Zero<Float>();
            auto highest = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                const auto value = x(Float4(image.getData() + index));
                sum += value;
                spectralSum += spectra[index][5];
                highest = std::max(highest, value);
            }
            Assert::AreEqual(One<Float>(), sum, static_cast<Float>(1e-4), L"the light", LINE_INFO());
            Assert::AreEqual(One<Float>(), spectralSum, static_cast<Float>(1e-4), L"the spectrum's", LINE_INFO());
            Assert::IsTrue(highest < static_cast<Float>(0.05), std::to_wstring(highest).c_str(), LINE_INFO());
        }

        TEST_METHOD(keepsTheOutlinesItExpects)
        {
            // a fog twice as bright within an outline, and one that gets brighter from pixel to pixel: both as they
            // are, half of the light in shadow everywhere, the shadows' noise evened out within the outlines
            const auto expected = [](const int column, const int row)
            {
                return static_cast<Float>((column < 11 ? 2 : 1) * (1 + 0.05 * row));
            };
            const auto noisy = [&expected](const int column, const int row)
            {
                return expected(column, row) * static_cast<Float>((column + row) % 2);
            };
            const auto depth = [](int, int) { return static_cast<Float>(4); };
            HDRImage image(Size2(Edge, Edge));
            SpectralImage spectra(Size2(Edge, Edge));
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                spectra[index] = Zero<Float8>();
            }
            filter(image, &spectra, expected, depth, expected);
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                const auto light = expected(static_cast<int>(index % Edge), static_cast<int>(index / Edge));
                const auto tolerance = static_cast<Float>(1e-4);
                Assert::AreEqual(light, x(Float4(image.getData() + index)), tolerance, L"the light", LINE_INFO());
                Assert::AreEqual(light, spectra[index][3], tolerance, L"its spectrum", LINE_INFO());
            }
            filter(image, nullptr, noisy, depth, expected);
            // (at the image's edges the taps of either kind aren't as many)
            for (auto row = 2; row + 2 < static_cast<int>(Edge); ++row)
            {
                for (auto column = 2; column + 2 < static_cast<int>(Edge); ++column)
                {
                    const auto index = static_cast<ASizeT>(row) * Edge + static_cast<ASizeT>(column);
                    const auto light = Half<Float>() * expected(column, row);
                    Assert::AreEqual(
                        light, x(Float4(image.getData() + index)), static_cast<Float>(0.15) * light, L"half of it",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(staysOnItsSideOfAJumpInDepth)
        {
            // light before the background at 8, none before an object at 2 in front of it
            HDRImage image(Size2(Edge, Edge));
            const auto inFront = [](const int column) { return column < 10; };
            filter(
                image, nullptr,
                [&](const int column, int) { return inFront(column) ? Zero<Float>() : One<Float>(); },
                [&](const int column, int) { return static_cast<Float>(inFront(column) ? 2 : 8); }
            );
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                Assert::AreEqual(
                    inFront(static_cast<int>(index % Edge)) ? Zero<Float>() : One<Float>(),
                    x(Float4(image.getData() + index)), static_cast<Float>(1e-5), L"its own side's", LINE_INFO()
                );
            }
        }

        TEST_METHOD(leavesPixelsWithoutFogAlone)
        {
            HDRImage image(Size2(Edge, Edge));
            filter(
                image, nullptr, [](int, int) { return Zero<Float>(); }, [](int, int) { return Zero<Float>(); }
            );
            for (auto index = Zero<ASizeT>(); index < Edge * Edge; ++index)
            {
                Assert::IsTrue(
                    allTrue(Float4(image.getData() + index) == Zero<Float4>()), L"as it was", LINE_INFO()
                );
            }
        }
    };
}
