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
                {L"fit", [](FormModel& form) { form.fit += 1.f; }},
                {L"bottomRadius", [](FormModel& form) { form.bottomRadius += 0.1f; }},
                {L"topRadius", [](FormModel& form) { form.topRadius += 0.1f; }},
                {L"radius", [](FormModel& form) { form.radius += 0.1f; }},
                {L"rounding", [](FormModel& form) { form.rounding += 0.1f; }},
                {L"size x", [](FormModel& form) { form.size[0] += 1.f; }},
                {L"size y", [](FormModel& form) { form.size[1] += 1.f; }},
                {L"size z", [](FormModel& form) { form.size[2] += 1.f; }},
                {L"tubeRadius", [](FormModel& form) { form.tubeRadius += 0.1f; }},
                {L"angle", [](FormModel& form) { form.angle += 1.f; }},
                {L"width", [](FormModel& form) { form.width += 0.1f; }},
                {L"bottomSize x", [](FormModel& form) { form.bottomSize[0] += 1.f; }},
                {L"bottomSize z", [](FormModel& form) { form.bottomSize[1] += 1.f; }},
                {L"topSize x", [](FormModel& form) { form.topSize[0] += 1.f; }},
                {L"topSize z", [](FormModel& form) { form.topSize[1] += 1.f; }},
                {L"hollowness", [](FormModel& form) { form.hollowness += 0.1f; }},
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
