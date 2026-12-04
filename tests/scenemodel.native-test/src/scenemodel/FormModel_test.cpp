#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (FormModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = FormModel::of(FormKind::Link);
            Assert::IsTrue(copy == FormModel::of(FormKind::Link), L"equal", LINE_INFO());
            Assert::IsFalse(copy != FormModel::of(FormKind::Link), L"not unequal", LINE_INFO());
            Assert::IsTrue(FormModel{} == FormModel::of(FormKind::Sphere), L"the default is the sphere", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(FormModel&)>> changes[]{
                {L"kind", [](FormModel& form) { form.kind = FormKind::Torus; }},
                {L"boxMapping", [](FormModel& form) { form.boxMapping = raytracer::BoxTextureMapping::Spherical; }},
                {L"mesh", [](FormModel& form) { form.mesh = "teapot"; }},
                {L"fit", [](FormModel& form) { form.fit += One<Float>(); }},
                {L"bottomRadius", [](FormModel& form) { form.bottomRadius += static_cast<Float>(0.1); }},
                {L"topRadius", [](FormModel& form) { form.topRadius += static_cast<Float>(0.1); }},
                {L"radius", [](FormModel& form) { form.radius += static_cast<Float>(0.1); }},
                {L"rounding", [](FormModel& form) { form.rounding += static_cast<Float>(0.1); }},
                {L"size x", [](FormModel& form) { form.size[0] += One<Float>(); }},
                {L"size y", [](FormModel& form) { form.size[1] += One<Float>(); }},
                {L"size z", [](FormModel& form) { form.size[2] += One<Float>(); }},
                {L"tubeRadius", [](FormModel& form) { form.tubeRadius += static_cast<Float>(0.1); }},
                {L"angle", [](FormModel& form) { form.angle += One<Float>(); }},
                {L"width", [](FormModel& form) { form.width += static_cast<Float>(0.1); }},
                {L"bottomSize x", [](FormModel& form) { form.bottomSize[0] += One<Float>(); }},
                {L"bottomSize z", [](FormModel& form) { form.bottomSize[1] += One<Float>(); }},
                {L"topSize x", [](FormModel& form) { form.topSize[0] += One<Float>(); }},
                {L"topSize z", [](FormModel& form) { form.topSize[1] += One<Float>(); }},
                {L"hollowness", [](FormModel& form) { form.hollowness += static_cast<Float>(0.1); }},
            };
            for (const auto& [name, change] : changes)
            {
                FormModel changed;
                change(changed);
                Assert::IsFalse(changed == FormModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != FormModel{}, name, LINE_INFO());
            }
        }
    };
}
