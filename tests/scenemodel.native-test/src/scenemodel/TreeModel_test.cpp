#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==
    TEST_CLASS (TreeModelTest)
    {
        public
        :
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(TreeModel&)>> changes[]{
                {L"seed", [](TreeModel& model) { ++model.seed; }},
                {L"height", [](TreeModel& model) { model.height += One<Float>(); }},
                {L"trunkRadius", [](TreeModel& model) { model.trunkRadius += One<Float>(); }},
                {L"flare", [](TreeModel& model) { model.flare += One<Float>(); }},
                {L"stems", [](TreeModel& model) { ++model.stems; }},
                {L"stemVariation", [](TreeModel& model) { model.stemVariation += static_cast<Float>(0.1); }},
                {L"lean", [](TreeModel& model) { model.lean += One<Float>(); }},
                {L"leanVariation", [](TreeModel& model) { model.leanVariation += One<Float>(); }},
                {L"forks", [](TreeModel& model) { ++model.forks; }},
                {L"forkAngle", [](TreeModel& model) { model.forkAngle += One<Float>(); }},
                {L"bend", [](TreeModel& model) { model.bend += static_cast<Float>(0.1); }},
                {L"wobble", [](TreeModel& model) { model.wobble += One<Float>(); }},
                {L"crown", [](TreeModel& model) { model.crown = raytracer::CrownShape::Cone; }},
                {L"thinning", [](TreeModel& model) { model.thinning += One<Float>(); }},
                {L"branches", [](TreeModel& model) { model.branches.emplace_back(); }},
                {L"a branch", [](TreeModel& model) { ++model.branches[1].count; }},
                {L"leaves", [](TreeModel& model) { ++model.leaves.count; }},
                {L"detail", [](TreeModel& model) { ++model.detail; }},
            };
            Assert::IsTrue(TreeModel(TreeModel{}) == TreeModel{}, L"a copy", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                TreeModel changed;
                change(changed);
                Assert::IsFalse(changed == TreeModel{}, name, LINE_INFO());
            }
        }
    };
}
