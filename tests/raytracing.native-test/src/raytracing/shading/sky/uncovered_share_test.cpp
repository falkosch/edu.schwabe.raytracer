#include "raytracing_tests.h"

#include <raytracing/shading/sky/uncovered_share.h>

namespace raytracer::test
{
    TEST_CLASS(UncoveredShareTest)
    {
        static constexpr auto Tolerance = static_cast<Float>(1e-4);

        // The share of 200000 points spread evenly over a disc that another one, as far away, leaves
        [[nodiscard]] static Float counted(const double radius, const double coverRadius, const double apart)
        {
            constexpr auto Points = 200000;
            auto free = 0;
            for (auto point = 0; point < Points; ++point)
            {
                const auto from = radius * std::sqrt((point + 0.5) / Points);
                const auto turn = 2.399963229728653 * point;
                const auto x = from * std::cos(turn) - apart;
                const auto y = from * std::sin(turn);
                free += x * x + y * y > coverRadius * coverRadius ? 1 : 0;
            }
            return static_cast<Float>(static_cast<double>(free) / Points);
        }

    public:
        TEST_METHOD(discsThatDontMeetOrLieWithinEachOther)
        {
            const auto small = static_cast<Float>(0.25);
            Assert::AreEqual(One<Float>(), sky::uncoveredShare(One<Float>(), small, static_cast<Float>(1.3)), L"apart",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), sky::uncoveredShare(small, One<Float>(), Half<Float>()), L"covered",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9375), sky::uncoveredShare(One<Float>(), small, Half<Float>()),
                             Tolerance, L"a ring", LINE_INFO());
        }

        TEST_METHOD(discsThatOverlap)
        {
            for (const auto cover : {0.4, 1.0, 3.0})
            {
                for (const auto share : {0.05, 0.3, 0.6, 0.95})
                {
                    const auto apart = std::abs(1.0 - cover) + share * (1.0 + cover - std::abs(1.0 - cover));
                    Assert::AreEqual(
                        counted(1.0, cover, apart),
                        sky::uncoveredShare(One<Float>(), static_cast<Float>(cover), static_cast<Float>(apart)),
                        static_cast<Float>(1e-3), L"by points", LINE_INFO()
                    );
                }
            }
        }
    };
}
