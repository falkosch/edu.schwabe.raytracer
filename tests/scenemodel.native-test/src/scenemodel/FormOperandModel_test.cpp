#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS(FormOperandModelTest)
    {
    public:
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(FormOperandModel&)>> changes[]{
                {L"form", [](FormOperandModel& operand) { operand.form.kind = FormKind::Box; }},
                {L"placement", [](FormOperandModel& operand) { operand.placement.anchor = Anchor::Bottom; }},
                {L"count x", [](FormOperandModel& operand) { operand.count[0] = 2; }},
                {L"count y", [](FormOperandModel& operand) { operand.count[1] = 2; }},
                {L"count z", [](FormOperandModel& operand) { operand.count[2] = 2; }},
                {L"spacing x", [](FormOperandModel& operand) { operand.spacing[0] = One<Float>(); }},
                {L"spacing y", [](FormOperandModel& operand) { operand.spacing[1] = One<Float>(); }},
                {L"spacing z", [](FormOperandModel& operand) { operand.spacing[2] = One<Float>(); }},
                {L"material", [](FormOperandModel& operand) { operand.material = MaterialModel{}; }},
            };
            Assert::IsTrue(FormOperandModel{} == FormOperandModel{}, L"equal", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                FormOperandModel changed;
                change(changed);
                Assert::IsFalse(changed == FormOperandModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != FormOperandModel{}, name, LINE_INFO());
            }
        }

        TEST_METHOD(countsTheCopiesOfItsGrid)
        {
            FormOperandModel operand;
            Assert::AreEqual(One<ASizeT>(), operand.copies(), L"one by default", LINE_INFO());
            operand.count = {4, 1, 3};
            Assert::AreEqual(ASizeT{12}, operand.copies(), L"4 x 1 x 3", LINE_INFO());
        }
    };
}
