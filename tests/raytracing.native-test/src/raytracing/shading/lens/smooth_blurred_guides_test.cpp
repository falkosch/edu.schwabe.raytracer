#include "raytracing_tests.h"

#include <raytracing/common/HDRImage.h>
#include <raytracing/shading/lens/smooth_blurred_guides.h>

#include <vectorization.h>

#include <cstring>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        constexpr ASizeT Side = 32;

        // Guides as a preview's primary rays leave them: every pixel the sum of one hit, a checkerboard of two surfaces
        // that face other ways and have other albedos
        struct NoisyGuides
        {
            HDRImage guides{Size2(Side, Side)};
            HDRImage albedos{Size2(Side, Side)};

            NoisyGuides()
            {
                for (auto row = Zero<ASizeT>(); row < Side; ++row)
                {
                    for (auto column = Zero<ASizeT>(); column < Side; ++column)
                    {
                        const auto first = (row + column) % 2 == 0;
                        // (the normal with the depth in w, the albedo with the number of hits)
                        guides[row * Side + column] = first ? Float4(1, 0, 0, 2) : Float4(0, 1, 0, 4);
                        albedos[row * Side + column] =
                            first ? Float4(One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>())
                                  : Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
                    }
                }
            }
        };

        [[nodiscard]] bool same(const HDRImage& a, const HDRImage& b)
        {
            return std::memcmp(a.getData(), b.getData(), Side * Side * sizeof(Float4)) == 0;
        }
    }

    TEST_CLASS(SmoothBlurredGuidesTest)
    {
    public:
        // What is in focus keeps its guides, bit for bit
        TEST_METHOD(sharpPixelsKeepTheirGuides)
        {
            NoisyGuides smoothed;
            const NoisyGuides before;
            smoothBlurredGuides(smoothed.guides, smoothed.albedos, std::vector<Float>(Side * Side, One<Float>()));
            Assert::IsTrue(same(before.guides, smoothed.guides), L"the guides", LINE_INFO());
            Assert::IsTrue(same(before.albedos, smoothed.albedos), L"the albedos", LINE_INFO());
            // (nor without blurs for the image)
            smoothBlurredGuides(smoothed.guides, smoothed.albedos, {});
            Assert::IsTrue(same(before.guides, smoothed.guides), L"no blurs", LINE_INFO());
        }

        // A blurred pixel's guides are those of the pixels around it: the two surfaces' in equal parts, whichever of
        // them its own ray met
        TEST_METHOD(blurredPixelsTakeTheGuidesOfTheBlursDisc)
        {
            NoisyGuides smoothed;
            smoothBlurredGuides(
                smoothed.guides, smoothed.albedos, std::vector<Float>(Side * Side, static_cast<Float>(16))
            );
            for (const auto pixel : {Side * 16 + 16, Side * 16 + 17})
            {
                const auto guide = smoothed.guides[pixel];
                const auto albedo = smoothed.albedos[pixel];
                const auto hits = w(albedo);
                Assert::IsTrue(hits > static_cast<Float>(30), L"many pixels' hits", LINE_INFO());
                const auto tolerance = static_cast<Float>(0.05);
                Assert::AreEqual(Half<Float>(), x(guide) / hits, tolerance, L"the normals' x", LINE_INFO());
                Assert::AreEqual(Half<Float>(), y(guide) / hits, tolerance, L"the normals' y", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(3), w(guide) / hits, static_cast<Float>(0.1), L"the depth", LINE_INFO());
                Assert::AreEqual(Half<Float>(), x(albedo) / hits, tolerance, L"the albedo", LINE_INFO());
            }
        }

        // What is in focus beside a blurred background is no part of the background's guides
        TEST_METHOD(aBlurredPixelLeavesOutWhatIsInFocusBesideIt)
        {
            NoisyGuides smoothed;
            auto blurs = std::vector<Float>(Side * Side, static_cast<Float>(16));
            // the left half is in focus, and a surface of its own
            for (auto row = Zero<ASizeT>(); row < Side; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Side / 2; ++column)
                {
                    blurs[row * Side + column] = Zero<Float>();
                    smoothed.guides[row * Side + column] = Float4(0, 0, 1, 1);
                    smoothed.albedos[row * Side + column] =
                        Float4(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>());
                }
            }
            smoothBlurredGuides(smoothed.guides, smoothed.albedos, blurs);
            const auto beside = Side * 16 + Side / 2;
            Assert::AreEqual(Zero<Float>(), z(smoothed.guides[beside]), L"none of its normal", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(smoothed.albedos[beside]), L"none of its albedo", LINE_INFO());
            Assert::IsTrue(w(smoothed.albedos[beside]) > static_cast<Float>(15), L"the blurred side's", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(smoothed.guides[beside - 1]), L"the sharp pixel stays", LINE_INFO());
        }
    };
}
