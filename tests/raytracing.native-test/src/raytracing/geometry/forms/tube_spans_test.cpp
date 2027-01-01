#include "raytracing_tests.h"

#include <raytracing/geometry/forms/SpanList.h>
#include <raytracing/geometry/forms/tube_spans.h>

#include <algorithm>
#include <initializer_list>
#include <iterator>

namespace raytracer::test
{
    TEST_CLASS(TubeSpansTest)
    {
        // the crossings of a line: entries in the even lanes, exits in the odd ones, none at infinity
        static SpanList spansOf(const std::initializer_list<double> crossings)
        {
            alignas(YMM_ALIGNMENT) Float lanes[8];
            std::fill(std::begin(lanes), std::end(lanes), Infinity<Float>());
            std::transform(crossings.begin(), crossings.end(), lanes, [](const double crossing) {
                return static_cast<Float>(crossing);
            });
            SpanList spans;
            addTubeSpans(
                RayCast(
                    Ray(OneW<Float4>(), OneX<Float4>()), Zero<Float4::VectorBoolType>(), Zero<Size2>(),
                    Infinity<Float>()
                ),
                Float8(lanes),
                NegativeInfinity<Float>(), spans
            );
            return spans;
        }

        static void assertSpan(const SpanList& spans, const ASizeT index, const double entry, const double exit)
        {
            const auto& span = *(spans.begin() + index);
            Assert::AreEqual(static_cast<Float>(entry), span.entry.distance, L"entry", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(exit), span.exit.distance, L"exit", LINE_INFO());
        }

    public:
        TEST_METHOD(twoSpansApartStayTwo)
        {
            const auto spans = spansOf({3, 4, 1, 2});
            Assert::AreEqual(Two<ASizeT>(), spans.count, L"count", LINE_INFO());
            assertSpan(spans, 0, 1, 2);
            assertSpan(spans, 1, 3, 4);
        }

        TEST_METHOD(twoSpansThatTouchAreOne)
        {
            // the entry at 2 sorted before the exit there, and the span from 2 to 3 was lost
            const auto spans = spansOf({1, 2, 2, 3});
            Assert::AreEqual(One<ASizeT>(), spans.count, L"count", LINE_INFO());
            assertSpan(spans, 0, 1, 3);
        }

        TEST_METHOD(aGrazeIsNoSpanAndLeavesTheNextOneAlone)
        {
            const auto spans = spansOf({1, 1, 2, 3});
            Assert::AreEqual(One<ASizeT>(), spans.count, L"count", LINE_INFO());
            assertSpan(spans, 0, 2, 3);
        }

        TEST_METHOD(aCrossingFoundTwiceCountsOnce)
        {
            const auto spans = spansOf({1, 3, 1, 3, 5, 6});
            Assert::AreEqual(Two<ASizeT>(), spans.count, L"count", LINE_INFO());
            assertSpan(spans, 0, 1, 3);
            assertSpan(spans, 1, 5, 6);
        }
    };
}
