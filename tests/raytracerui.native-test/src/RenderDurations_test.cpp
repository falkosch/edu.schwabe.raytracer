#include "raytracerui_tests.h"

#include <RenderDurations.h>

namespace raytracerui::test
{
    TEST_CLASS(RenderDurationsTest)
    {
    public:
        TEST_METHOD(withoutRendersOnlyFullRendersCountAsSlow)
        {
            const auto durations = RenderDurations();
            Assert::IsFalse(durations.expectsSlowRender(false), L"fast preview", LINE_INFO());
            Assert::IsTrue(durations.expectsSlowRender(true), L"full render", LINE_INFO());
        }

        TEST_METHOD(aKindIsSlowWhenItsAverageExceedsHalfASecond)
        {
            auto durations = RenderDurations();
            durations.add(false, 0.3);
            Assert::IsFalse(durations.expectsSlowRender(false), L"0.3 s", LINE_INFO());
            // (0.3 + 1.1) / 2 = 0.7
            durations.add(false, 1.1);
            Assert::AreEqual(0.7, durations.average(false), 1e-12, L"average", LINE_INFO());
            Assert::IsTrue(durations.expectsSlowRender(false), L"0.7 s", LINE_INFO());
            // (0.7 + 0.2) / 2 = 0.45: the last renders weigh most
            durations.add(false, 0.2);
            Assert::IsFalse(durations.expectsSlowRender(false), L"0.45 s", LINE_INFO());
        }

        TEST_METHOD(theKindsHaveAveragesOfTheirOwn)
        {
            auto durations = RenderDurations();
            durations.add(true, 0.2);
            durations.add(false, 3.0);
            Assert::IsFalse(durations.expectsSlowRender(true), L"a quick full render", LINE_INFO());
            Assert::IsTrue(durations.expectsSlowRender(false), L"a slow preview", LINE_INFO());
            Assert::AreEqual(0.2, durations.average(true), 1e-12, L"full renders", LINE_INFO());
            Assert::AreEqual(3.0, durations.average(false), 1e-12, L"previews", LINE_INFO());
        }
    };
}
