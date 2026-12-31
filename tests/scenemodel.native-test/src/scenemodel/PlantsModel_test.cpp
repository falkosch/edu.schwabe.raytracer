#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==
    TEST_CLASS (PlantsModelTest)
    {
        public
        :
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(PlantsModel&)>> changes[]{
                {L"name", [](PlantsModel& model) { model.name = "spruces"; }},
                {L"form", [](PlantsModel& model) { model.plant.form.kind = FormKind::Tree; }},
                {L"material", [](PlantsModel& model) { model.plant.material.type = MaterialType::Metal; }},
                {L"meshMaterials", [](PlantsModel& model) { model.plant.meshMaterials.emplace_back(); }},
                {L"seed", [](PlantsModel& model) { ++model.seed; }},
                {L"variants", [](PlantsModel& model) { ++model.variants; }},
                {L"dead", [](PlantsModel& model) { model.dead += static_cast<Float>(0.1); }},
                {L"density", [](PlantsModel& model) { model.density += One<Float>(); }},
                {L"spacing", [](PlantsModel& model) { model.spacing += One<Float>(); }},
                {L"leastSize", [](PlantsModel& model) { model.leastSize += One<Float>(); }},
                {L"mostSize", [](PlantsModel& model) { model.mostSize += One<Float>(); }},
                {L"lowest", [](PlantsModel& model) { model.lowest = Zero<Float>(); }},
                {L"highest", [](PlantsModel& model) { model.highest = Zero<Float>(); }},
                {L"flattest", [](PlantsModel& model) { model.flattest += One<Float>(); }},
                {L"steepest", [](PlantsModel& model) { model.steepest += One<Float>(); }},
            };
            Assert::IsTrue(PlantsModel(PlantsModel{}) == PlantsModel{}, L"a copy", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                PlantsModel changed;
                change(changed);
                Assert::IsFalse(changed == PlantsModel{}, name, LINE_INFO());
            }
        }
    };
}
