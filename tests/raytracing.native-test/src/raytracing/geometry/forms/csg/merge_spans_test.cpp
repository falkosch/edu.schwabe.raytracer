#include "raytracing_tests.h"

#include <raytracing/geometry/forms/csg/merge_spans.h>

#include <initializer_list>
#include <utility>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        using Distances = std::vector<std::pair<double, double>>;

        // Spans of the given distances, each bound's surface telling where it comes from: the operand times 100 plus
        // the bound's index (entries even, exits odd)
        SpanList spansOf(const Distances& distances, const UInt_32 operand)
        {
            SpanList spans;
            auto index = Zero<UInt_32>();
            for (const auto& [entry, exit] : distances)
            {
                spans.add(
                    static_cast<Float>(entry), 100 * operand + index, static_cast<Float>(exit),
                    100 * operand + index + 1
                );
                index += 2;
            }
            return spans;
        }

        SpanList merged(const CSGOperation operation, const SpanList& first, const SpanList& second)
        {
            SpanList spans;
            mergeSpans(operation, first, second, spans);
            return spans;
        }

        // The merged spans' distances and surfaces, as (entry, entry surface, exit, exit surface)
        void assertSpans(
            const std::initializer_list<std::initializer_list<double>> expected, const SpanList& actual,
            const wchar_t* message
        )
        {
            Assert::AreEqual(expected.size(), static_cast<size_t>(actual.count), message, LINE_INFO());
            auto span = actual.begin();
            for (const auto& values : expected)
            {
                const auto* value = values.begin();
                Assert::AreEqual(static_cast<Float>(value[0]), span->entry.distance, message, LINE_INFO());
                Assert::AreEqual(static_cast<UInt_32>(value[1]), span->entry.surface, message, LINE_INFO());
                Assert::AreEqual(static_cast<Float>(value[2]), span->exit.distance, message, LINE_INFO());
                Assert::AreEqual(static_cast<UInt_32>(value[3]), span->exit.surface, message, LINE_INFO());
                ++span;
            }
        }

        constexpr auto Inf = std::numeric_limits<double>::infinity();

        // the spans with their surfaces cut out
        SpanList cutOut(SpanList spans)
        {
            for (auto& [entry, exit] : spans)
            {
                entry.cutOut = true;
                exit.cutOut = true;
            }
            return spans;
        }
    }

    TEST_CLASS(MergeSpansTest)
    {
    public:
        // The solid stays what it is; of two surfaces at one place the one that is there is seen
        TEST_METHOD(aSurfaceThatIsThereStandsForOneThatIsCutOut)
        {
            const auto whole = spansOf({{1, 3}}, 1);
            const auto open = cutOut(spansOf({{1, 3}}, 2));
            for (const auto operation : {CSGOperation::Union, CSGOperation::Intersection})
            {
                for (const auto& spans : {merged(operation, whole, open), merged(operation, open, whole)})
                {
                    assertSpans({{1, 100, 3, 101}}, spans, L"the whole one's surfaces");
                    Assert::IsFalse(spans.spans[0].entry.cutOut || spans.spans[0].exit.cutOut, L"there", LINE_INFO());
                }
            }
            const auto both = merged(CSGOperation::Union, open, cutOut(spansOf({{1, 3}}, 3)));
            assertSpans({{1, 200, 3, 201}}, both, L"both cut out: the first one's");
            Assert::IsTrue(both.spans[0].entry.cutOut && both.spans[0].exit.cutOut, L"cut out", LINE_INFO());

            // a cut whose end lies in the first one's open face, and where the subtracted surface alone is open
            const auto difference = merged(CSGOperation::Difference, spansOf({{0, 4}}, 1), open);
            assertSpans({{0, 100, 1, 200}, {3, 201, 4, 101}}, difference, L"the solid without the cut");
            Assert::IsFalse(
                difference.spans[0].entry.cutOut || difference.spans[1].exit.cutOut, L"its own", LINE_INFO()
            );
            Assert::IsTrue(
                difference.spans[0].exit.cutOut && difference.spans[1].entry.cutOut, L"the cut's", LINE_INFO()
            );
            const auto ending = merged(CSGOperation::Difference, cutOut(spansOf({{1, 4}}, 1)), spansOf({{0, 1}}, 2));
            assertSpans({{1, 201, 4, 101}}, ending, L"the cut's end in the open face");
            Assert::IsFalse(ending.spans[0].entry.cutOut, L"which is there", LINE_INFO());
        }

        TEST_METHOD(emptyOperands)
        {
            const auto none = spansOf({}, 0);
            const auto some = spansOf({{1, 2}}, 1);
            assertSpans({{1, 100, 2, 101}}, merged(CSGOperation::Union, none, some), L"union");
            assertSpans({}, merged(CSGOperation::Intersection, none, some), L"intersection");
            assertSpans({}, merged(CSGOperation::Difference, none, some), L"difference of none");
            const auto first = spansOf({{1, 2}}, 0);
            assertSpans({{1, 0, 2, 1}}, merged(CSGOperation::Difference, first, none), L"difference without");
            assertSpans({}, merged(CSGOperation::Union, none, none), L"neither");
        }

        TEST_METHOD(overlappingSpans)
        {
            const auto first = spansOf({{1, 3}}, 0);
            const auto second = spansOf({{2, 4}}, 1);
            assertSpans({{1, 0, 4, 101}}, merged(CSGOperation::Union, first, second), L"union");
            assertSpans({{2, 100, 3, 1}}, merged(CSGOperation::Intersection, first, second), L"intersection");
            // the second's entry ends the difference
            assertSpans({{1, 0, 2, 100}}, merged(CSGOperation::Difference, first, second), L"difference");
            assertSpans({{3, 1, 4, 101}}, merged(CSGOperation::Difference, second, first), L"the other difference");
        }

        TEST_METHOD(nestedSpans)
        {
            const auto outer = spansOf({{1, 6}}, 0);
            const auto inner = spansOf({{2, 3}}, 1);
            assertSpans({{1, 0, 6, 1}}, merged(CSGOperation::Union, outer, inner), L"union");
            assertSpans({{2, 100, 3, 101}}, merged(CSGOperation::Intersection, outer, inner), L"intersection");
            // a hollow: the inner's exit enters the difference again
            assertSpans({{1, 0, 2, 100}, {3, 101, 6, 1}}, merged(CSGOperation::Difference, outer, inner), L"hollow");
            const auto innerFirst = spansOf({{2, 3}}, 0);
            const auto outerSecond = spansOf({{1, 6}}, 1);
            assertSpans({}, merged(CSGOperation::Difference, innerFirst, outerSecond), L"all taken away");
        }

        TEST_METHOD(separateSpans)
        {
            const auto first = spansOf({{1, 2}, {5, 6}}, 0);
            const auto second = spansOf({{3, 4}}, 1);
            assertSpans(
                {{1, 0, 2, 1}, {3, 100, 4, 101}, {5, 2, 6, 3}}, merged(CSGOperation::Union, first, second), L"union"
            );
            assertSpans({}, merged(CSGOperation::Intersection, first, second), L"intersection");
            assertSpans(
                {{1, 0, 2, 1}, {5, 2, 6, 3}}, merged(CSGOperation::Difference, first, second), L"difference"
            );
        }

        TEST_METHOD(touchingSpansJoinWithoutAGap)
        {
            const auto first = spansOf({{1, 2}}, 0);
            const auto second = spansOf({{2, 3}}, 1);
            assertSpans({{1, 0, 3, 101}}, merged(CSGOperation::Union, first, second), L"union");
            assertSpans({}, merged(CSGOperation::Intersection, first, second), L"intersection");
            assertSpans({{1, 0, 2, 1}}, merged(CSGOperation::Difference, first, second), L"difference");
            // shared bounds: the first operand's
            const auto same = spansOf({{1, 2}}, 1);
            assertSpans({{1, 0, 2, 1}}, merged(CSGOperation::Union, first, same), L"union of the same");
            assertSpans({{1, 0, 2, 1}}, merged(CSGOperation::Intersection, first, same), L"intersection of the same");
            assertSpans({}, merged(CSGOperation::Difference, first, same), L"difference of the same");
        }

        TEST_METHOD(crossingsApartByRoundingCountAsOne)
        {
            // surfaces that coincide cross a few eps apart, either way round: no speck of a span between them
            const auto apart = 2.0 * (1.0 + 8.0 * static_cast<double>(Epsilon<Float>()));
            const auto first = spansOf({{1, 2}}, 0);
            Assert::AreEqual(ASizeT{1}, merged(CSGOperation::Union, first, spansOf({{apart, 3}}, 1)).count,
                             L"side by side", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, merged(CSGOperation::Intersection, spansOf({{1, apart}}, 0),
                                               spansOf({{2, 3}}, 1)).count, L"touching", LINE_INFO());
            // a hole as deep as the plate: its ends in the plate's faces
            const auto plate = spansOf({{2, 4}}, 0);
            const auto further = 4.0 * (1.0 + 8.0 * static_cast<double>(Epsilon<Float>()));
            Assert::AreEqual(ASizeT{0}, merged(CSGOperation::Difference, plate, spansOf({{apart, 4}}, 1)).count,
                             L"the hole's end behind the face", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, merged(CSGOperation::Difference, spansOf({{apart, further}}, 0),
                                               spansOf({{2, 4}}, 1)).count, L"before it", LINE_INFO());
            // farther apart: a thin span of its own
            Assert::AreEqual(ASizeT{1}, merged(CSGOperation::Difference, plate, spansOf({{2.01, 4}}, 1)).count,
                             L"a thin part", LINE_INFO());
        }

        TEST_METHOD(originInside)
        {
            // spans that began behind the ray (its own surface's, or a half-space's) and run on to infinity
            const auto first = spansOf({{-Inf, 2}}, 0);
            const auto second = spansOf({{1, Inf}}, 1);
            assertSpans({{-Inf, 0, Inf, 101}}, merged(CSGOperation::Union, first, second), L"union");
            assertSpans({{1, 100, 2, 1}}, merged(CSGOperation::Intersection, first, second), L"intersection");
            assertSpans({{-Inf, 0, 1, 100}}, merged(CSGOperation::Difference, first, second), L"difference");
            const auto both = spansOf({{-Inf, 3}}, 1);
            assertSpans({{-Inf, 0, 2, 1}}, merged(CSGOperation::Intersection, first, both), L"inside both");
            assertSpans({{2, 1, 3, 101}}, merged(CSGOperation::Difference, both, first), L"out of the subtracted");
        }

        TEST_METHOD(knownAsFarAsBothOperands)
        {
            // the first operand's spans ended at 5: what lies beyond isn't known
            auto first = spansOf({{1, 2}, {4, 6}}, 0);
            first.knownUntil = static_cast<Float>(5);
            const auto second = spansOf({{3, 7}}, 1);
            const auto spans = merged(CSGOperation::Union, first, second);
            Assert::AreEqual(static_cast<Float>(5), spans.knownUntil, L"known until", LINE_INFO());
            assertSpans({{1, 0, 2, 1}, {3, 100, 5, 0}}, spans, L"the inside running on unknown");
            const auto intersection = merged(CSGOperation::Intersection, first, second);
            assertSpans({{4, 2, 5, 0}}, intersection, L"intersection");
        }
    };
}
