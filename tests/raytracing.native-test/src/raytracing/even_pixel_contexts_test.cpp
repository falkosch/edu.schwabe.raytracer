#include "raytracing_tests.h"

#include <raytracing/even_pixel_contexts.h>
#include <raytracing/pixel_context.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <random>

namespace raytracer::test
{
    TEST_CLASS(EvenPixelContextsTest)
    {
        static constexpr ASizeT Contexts = 8;

        // A wall facing the viewer at the distance 4, white, a sub-sample per pixel, and its image: the light of each
        // pixel by its place and context
        struct Setting
        {
            HDRImage image;
            HDRImage guides;
            HDRImage albedos;
            HDRImage shown;

            Setting(const Size2& size, const std::function<double(const Size2&, ASizeT)>& light)
                : image(size), guides(size), albedos(size), shown(size)
            {
                for (auto index = Zero<ASizeT>(); index < x(size) * y(size); ++index)
                {
                    const auto pixel = Size2(index % x(size), index / x(size));
                    image[index] = blend<false, false, false, true>(
                        Float4(static_cast<Float>(light(pixel, pixelContext(pixel, Contexts)))), Half<Float4>()
                    );
                    guides[index] = Float4(Zero<Float>(), Zero<Float>(), One<Float>(), static_cast<Float>(4));
                    albedos[index] = One<Float4>();
                    shown[index] = NegativeOne<Float4>();
                }
            }

            void show(const Size2& start, const Size2& extent)
            {
                evenPixelContexts(image, guides, albedos, start, extent, Contexts, shown);
            }

            [[nodiscard]] double at(const ASizeT px, const ASizeT py) const
            {
                return static_cast<double>(x(shown[py * x(shown.getResolution()) + px]));
            }
        };

        // The mean and the standard deviation of the shown pixels of the size
        [[nodiscard]] static std::pair<double, double> spreadOf(const Setting& setting, const ASizeT size)
        {
            auto sum = 0.0;
            auto squares = 0.0;
            for (auto py = Zero<ASizeT>(); py < size; ++py)
            {
                for (auto px = Zero<ASizeT>(); px < size; ++px)
                {
                    sum += setting.at(px, py);
                    squares += setting.at(px, py) * setting.at(px, py);
                }
            }
            const auto count = static_cast<double>(size * size);
            return {sum / count, std::sqrt(std::max(squares / count - (sum / count) * (sum / count), 0.0))};
        }

    public:
        TEST_METHOD(aSaturatedColoursPatternGoes)
        {
            Setting setting(Size2(8, 8), [](const Size2&, const ASizeT context) { return 0.6 + 0.1 * context; });
            setting.show(Zero<Size2>(), Size2(8, 8));
            const auto [mean, spread] = spreadOf(setting, 8);
            Assert::AreEqual(0.95, mean, 0.02, L"the light stays", LINE_INFO());
            Assert::AreEqual(0.0, spread, 1e-5, L"even", LINE_INFO());
            Assert::AreEqual(Half<Float>(), w(setting.shown[0]), L"w stays", LINE_INFO());
        }

        TEST_METHOD(aLampsLineInThreeContextsShowsInAllPixels)
        {
            const auto line = [](const Size2&, const ASizeT context) { return context < 3 ? 1.0 : 0.0; };
            Setting setting(Size2(16, 16), line);
            setting.show(Zero<Size2>(), Size2(16, 16));
            const auto [mean, spread] = spreadOf(setting, 16);
            auto lit = 0;
            for (auto index = Zero<ASizeT>(); index < 256; ++index)
            {
                lit += pixelContext(Size2(index % 16, index / 16), Contexts) < 3 ? 1 : 0;
            }
            Assert::AreEqual(lit / 256.0, mean, 0.002, L"the light stays", LINE_INFO());
            Assert::AreEqual(0.0, spread, 0.03, L"even", LINE_INFO());
        }

        TEST_METHOD(theNoiseStays)
        {
            std::mt19937 random{7};
            std::uniform_real_distribution noise{0.5, 1.5};
            std::vector<double> factors(256);
            std::ranges::generate(factors, [&] { return noise(random); });
            const auto light = [&](const Size2& pixel, const ASizeT context)
            {
                return factors[y(pixel) * 16 + x(pixel)] * (0.65 + 0.1 * static_cast<double>(context));
            };
            Setting setting(Size2(16, 16), light);
            setting.show(Zero<Size2>(), Size2(16, 16));
            const auto [mean, spread] = spreadOf(setting, 16);
            Assert::AreEqual(1.0, mean, 0.04, L"the light stays", LINE_INFO());
            // (uniform noise of half its mean to either side; the means of a context's 8 pixels take a little of it)
            Assert::AreEqual(0.5 / std::sqrt(3.0), spread, 0.04, L"the noise", LINE_INFO());
        }

        // What isn't of the wall takes none of its light: another colour, another side, something 7 % in front of it
        TEST_METHOD(otherSurfacesKeepTheirLight)
        {
            const auto line = [](const Size2& pixel, const ASizeT context)
            {
                return context < 3 && x(pixel) < 5 ? 1.0 : 0.0;
            };
            for (const auto kind : {0, 1, 2})
            {
                Setting setting(Size2(8, 8), line);
                for (auto index = Zero<ASizeT>(); index < 64; ++index)
                {
                    if (index % 8 < 5)
                    {
                        continue;
                    }
                    if (kind == 0)
                    {
                        setting.albedos[index] = OneW<Float4>();
                    }
                    else
                    {
                        setting.guides[index] = kind == 1
                            ? Float4(One<Float>(), Zero<Float>(), Zero<Float>(), static_cast<Float>(4))
                            : Float4(Zero<Float>(), Zero<Float>(), One<Float>(), static_cast<Float>(3.72));
                    }
                }
                setting.show(Zero<Size2>(), Size2(8, 8));
                for (auto py = Zero<ASizeT>(); py < 8; ++py)
                {
                    Assert::IsTrue(setting.at(2, py) > 0.25, L"the wall's line", LINE_INFO());
                    Assert::AreEqual(0.0, setting.at(6, py), 1e-6, std::to_wstring(kind).c_str(), LINE_INFO());
                }
            }
        }

        // A slanted wall is one surface, however far its depth runs
        TEST_METHOD(aSlantedWallIsOneSurface)
        {
            Setting setting(Size2(8, 8), [](const Size2&, const ASizeT context) { return 0.6 + 0.1 * context; });
            for (auto index = Zero<ASizeT>(); index < 64; ++index)
            {
                const auto depth = static_cast<Float>(4) + static_cast<Float>(index % 8) * Half<Float>();
                setting.guides[index] = blend<false, false, false, true>(setting.guides[index], Float4(depth));
            }
            setting.show(Zero<Size2>(), Size2(8, 8));
            Assert::AreEqual(0.0, spreadOf(setting, 8).second, 1e-5, L"even", LINE_INFO());
        }

        // A speck stays one: the pixels of its context don't go dark by it, and one that is no number leaves the others
        TEST_METHOD(aSpeckStaysAlone)
        {
            for (const auto speck : {1000.0, std::numeric_limits<double>::quiet_NaN()})
            {
                const auto light = [&](const Size2& pixel, ASizeT)
                {
                    return x(pixel) == 3 && y(pixel) == 4 ? speck : 1.0;
                };
                Setting setting(Size2(8, 8), light);
                setting.show(Zero<Size2>(), Size2(8, 8));
                for (auto index = Zero<ASizeT>(); index < 64; ++index)
                {
                    if (index != 35)
                    {
                        Assert::AreEqual(1.0, setting.at(index % 8, index / 8), 0.35, L"beside it", LINE_INFO());
                    }
                }
                Assert::IsTrue(std::isfinite(setting.at(3, 4)), L"a number", LINE_INFO());
                Assert::IsTrue(!(speck > 0.0) || setting.at(3, 4) > 400.0, L"the speck", LINE_INFO());
            }
        }

        // Tiles of any size, also at the image's edge; the pixels around them aren't written
        TEST_METHOD(tilesOfAnySize)
        {
            for (const auto& extent : {Size2(1, 1), Size2(5, 3), Size2(11, 9), Size2(13, 17)})
            {
                Setting setting(Size2(20, 20), [](const Size2&, ASizeT) { return 1.0; });
                const auto start = Size2(20, 20) - extent;
                setting.show(start, extent);
                for (auto index = Zero<ASizeT>(); index < 400; ++index)
                {
                    const auto isInside = index % 20 >= x(start) && index / 20 >= y(start);
                    Assert::AreEqual(
                        isInside ? 1.0 : -1.0, setting.at(index % 20, index / 20), 1e-5, L"written", LINE_INFO()
                    );
                }
            }
        }
    };
}
