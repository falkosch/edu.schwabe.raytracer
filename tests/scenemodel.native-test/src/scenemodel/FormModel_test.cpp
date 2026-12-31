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
                {L"profile", [](FormModel& form) { form.profile.emplace_back(One<Float>(), Zero<Float>()); }},
                {L"smoothing", [](FormModel& form) { form.smoothing += One<Float>(); }},
                {L"path", [](FormModel& form) { form.path.push_back(One<Float3>()); }},
                {L"landscape", [](FormModel& form) { ++form.landscape.seed; }},
                {L"tree", [](FormModel& form) { ++form.tree.seed; }},
                {L"operation", [](FormModel& form) { form.operation = raytracer::CSGOperation::Union; }},
                {L"operands", [](FormModel& form) { form.operands.emplace_back(); }},
                {L"cutouts", [](FormModel& form) { form.cutouts.emplace_back(); }},
            };
            for (const auto& [name, change] : changes)
            {
                FormModel changed;
                change(changed);
                Assert::IsFalse(changed == FormModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != FormModel{}, name, LINE_INFO());
            }
        }

        TEST_METHOD(comparesTheOperandsFormsAndPlacements)
        {
            const auto csg = FormModel::of(FormKind::CSG);
            Assert::IsTrue(csg == FormModel::of(FormKind::CSG), L"equal", LINE_INFO());
            auto reshaped = csg;
            reshaped.operands[0].form.kind = FormKind::Box;
            Assert::IsFalse(reshaped == csg, L"an operand's form", LINE_INFO());
            auto moved = csg;
            moved.operands[1].placement.translation[0] += One<Float>();
            Assert::IsFalse(moved == csg, L"an operand's placement", LINE_INFO());
            auto nested = csg;
            nested.operands[1].form = FormModel::of(FormKind::CSG);
            auto nestedMoved = nested;
            nestedMoved.operands[1].form.operands[0].placement.anchor = Anchor::Bottom;
            Assert::IsFalse(nestedMoved == nested, L"a nested operand's placement", LINE_INFO());
        }

        // What an operand's material is changes in place, whether it has one changes the compiled form
        TEST_METHOD(sameShapeLeavesOutWhatTheOperandsMaterialsAre)
        {
            auto csg = FormModel::of(FormKind::CSG);
            csg.operands[1].form = FormModel::of(FormKind::CSG);
            Assert::IsTrue(sameShape(csg, csg), L"the same", LINE_INFO());
            Assert::IsFalse(sameShape(csg, FormModel::of(FormKind::Sphere)), L"another kind", LINE_INFO());
            auto own = csg;
            own.operands[1].form.operands[1].material = MaterialModel{};
            Assert::IsFalse(sameShape(own, csg), L"a nested operand with a material of its own", LINE_INFO());
            auto recoloured = own;
            recoloured.operands[1].form.operands[1].material->color = Color::grey(Half<Float>());
            Assert::IsFalse(recoloured == own, L"not equal", LINE_INFO());
            Assert::IsTrue(sameShape(recoloured, own), L"but the same shape", LINE_INFO());
            auto moved = recoloured;
            moved.operands[1].form.operands[1].placement.translation[0] += One<Float>();
            Assert::IsFalse(sameShape(moved, own), L"moved too", LINE_INFO());
        }
    };
}
