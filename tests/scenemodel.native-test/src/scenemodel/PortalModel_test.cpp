#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (PortalModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            PortalModel given;
            given.name = "window";
            given.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            given.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            given.size = Float2(static_cast<Float>(8.2), static_cast<Float>(3.4));
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(PortalModel{} == PortalModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(isAnUnturnedSquareByDefault)
        {
            const PortalModel portal;
            Assert::IsTrue(allTrue(portal.rotation == Zero<Float3>()), L"facing +z", LINE_INFO());
            Assert::IsTrue(allTrue(portal.size == One<Float2>()), L"1 x 1", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(PortalModel&)>> changes[]{
                {L"name", [](PortalModel& portal) { portal.name = "door"; }},
                {L"position x", [](PortalModel& portal) { portal.position[0] += One<Float>(); }},
                {L"position y", [](PortalModel& portal) { portal.position[1] += One<Float>(); }},
                {L"position z", [](PortalModel& portal) { portal.position[2] += One<Float>(); }},
                {L"rotation x", [](PortalModel& portal) { portal.rotation[0] += One<Float>(); }},
                {L"rotation y", [](PortalModel& portal) { portal.rotation[1] += One<Float>(); }},
                {L"rotation z", [](PortalModel& portal) { portal.rotation[2] += One<Float>(); }},
                {L"width", [](PortalModel& portal) { portal.size[0] += One<Float>(); }},
                {L"height", [](PortalModel& portal) { portal.size[1] += One<Float>(); }},
            };
            for (const auto& [name, change] : changes)
            {
                PortalModel changed;
                change(changed);
                Assert::IsFalse(changed == PortalModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != PortalModel{}, name, LINE_INFO());
            }
        }
    };
}
