#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (SpotModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            auto given = SpotModel{};
            given.tilt = Float2(static_cast<Float>(10), static_cast<Float>(-20));
            given.barnDoors = SpotBarnDoorsModel{};
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(SpotModel{} == SpotModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(SpotModel&)>> changes[]{
                {L"emitter", [](SpotModel& spot) { spot.emitter.radius += One<Float>(); }},
                {L"shutter", [](SpotModel& spot) { spot.shutter.size[1] += One<Float>(); }},
                {L"length", [](SpotModel& spot) { spot.length += One<Float>(); }},
                {L"filter", [](SpotModel& spot) { spot.filter = SpotFilter::Honeycomb; }},
                {L"cutoffAngle", [](SpotModel& spot) { spot.cutoffAngle += One<Float>(); }},
                {L"gel", [](SpotModel& spot) { spot.gel = Color::grey(Half<Float>()); }},
                {L"gobo", [](SpotModel& spot) { spot.gobo = SpotGoboModel{}; }},
                {L"reflector", [](SpotModel& spot) { spot.reflector = Color::grey(Half<Float>()); }},
                {L"focus", [](SpotModel& spot) { spot.focus = One<Float>(); }},
                {L"barnDoors", [](SpotModel& spot) { spot.barnDoors = SpotBarnDoorsModel{}; }},
                {L"tilt u", [](SpotModel& spot) { spot.tilt[0] += One<Float>(); }},
                {L"tilt v", [](SpotModel& spot) { spot.tilt[1] += One<Float>(); }},
                {L"housing", [](SpotModel& spot) { spot.housing = true; }},
            };
            for (const auto& [name, change] : changes)
            {
                SpotModel changed;
                change(changed);
                Assert::IsFalse(changed == SpotModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != SpotModel{}, name, LINE_INFO());
            }
        }
    };
}
