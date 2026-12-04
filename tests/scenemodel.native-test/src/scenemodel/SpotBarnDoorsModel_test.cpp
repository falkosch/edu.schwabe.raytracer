#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (SpotBarnDoorsModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const SpotBarnDoorsModel given{Float2(Two<Float>(), One<Float>()), Half<Float>()};
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(SpotBarnDoorsModel{} == SpotBarnDoorsModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(SpotBarnDoorsModel&)>> changes[]{
                {L"size u", [](SpotBarnDoorsModel& doors) { doors.size[0] += One<Float>(); }},
                {L"size v", [](SpotBarnDoorsModel& doors) { doors.size[1] += One<Float>(); }},
                {L"distance", [](SpotBarnDoorsModel& doors) { doors.distance += One<Float>(); }},
            };
            for (const auto& [name, change] : changes)
            {
                SpotBarnDoorsModel changed;
                change(changed);
                Assert::IsFalse(changed == SpotBarnDoorsModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != SpotBarnDoorsModel{}, name, LINE_INFO());
            }
        }
    };
}
