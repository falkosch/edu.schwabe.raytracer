#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (SpotOutlineModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const SpotOutlineModel given{
                SpotOutlineShape::Rectangle, Half<Float>(), Float2(Two<Float>(), One<Float>())
            };
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(SpotOutlineModel{} == SpotOutlineModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(SpotOutlineModel&)>> changes[]{
                {L"shape", [](SpotOutlineModel& outline) { outline.shape = SpotOutlineShape::Rectangle; }},
                {L"radius", [](SpotOutlineModel& outline) { outline.radius += One<Float>(); }},
                {L"size u", [](SpotOutlineModel& outline) { outline.size[0] += One<Float>(); }},
                {L"size v", [](SpotOutlineModel& outline) { outline.size[1] += One<Float>(); }},
            };
            for (const auto& [name, change] : changes)
            {
                SpotOutlineModel changed;
                change(changed);
                Assert::IsFalse(changed == SpotOutlineModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != SpotOutlineModel{}, name, LINE_INFO());
            }
        }
    };
}
