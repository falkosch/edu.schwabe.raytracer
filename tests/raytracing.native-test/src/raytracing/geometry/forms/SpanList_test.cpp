#include "raytracing_tests.h"

#include <raytracing/geometry/forms/SpanList.h>

namespace raytracer::test
{
    TEST_CLASS(SpanListTest)
    {
    public:
        TEST_METHOD(startsEmptyAndKnownAllAlong)
        {
            const SpanList spans;
            Assert::IsTrue(spans.empty(), L"empty", LINE_INFO());
            Assert::IsTrue(spans.begin() == spans.end(), L"no spans", LINE_INFO());
            Assert::IsTrue(spans.knownUntil == Infinity<Float>(), L"known", LINE_INFO());
        }

        TEST_METHOD(keepsTheSpansAndTheirSurfaces)
        {
            SpanList spans;
            spans.add(One<Float>(), 2, Two<Float>(), 3);
            Assert::AreEqual(One<ASizeT>(), spans.count, L"count", LINE_INFO());
            const auto& span = *spans.begin();
            Assert::AreEqual(One<Float>(), span.entry.distance, L"entry", LINE_INFO());
            Assert::AreEqual(2u, span.entry.surface, L"entry surface", LINE_INFO());
            Assert::AreEqual(Two<Float>(), span.exit.distance, L"exit", LINE_INFO());
            Assert::AreEqual(3u, span.exit.surface, L"exit surface", LINE_INFO());
            Assert::AreEqual(0u, span.exit.operands, L"no operands yet", LINE_INFO());
            Assert::IsFalse(span.exit.flipped, L"outwards", LINE_INFO());
        }

        TEST_METHOD(isKnownUpToTheFirstSpanThatDoesNotFit)
        {
            SpanList spans;
            for (auto index = Zero<ASizeT>(); index < SpanList::Capacity + 2; ++index)
            {
                const auto entry = static_cast<Float>(2 * index);
                spans.add(entry, 0, entry + One<Float>(), 0);
            }
            Assert::AreEqual(SpanList::Capacity, spans.count, L"full", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2 * SpanList::Capacity), spans.knownUntil, L"known until", LINE_INFO());
        }
    };
}
