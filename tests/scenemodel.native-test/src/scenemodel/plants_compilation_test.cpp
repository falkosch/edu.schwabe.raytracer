#include "scenemodel_tests.h"

#include <scenemodel/plants_compilation.h>
#include <scenemodel/tree_compilation.h>

#include <algorithm>
#include <limits>

namespace scenemodel::test
{
    TEST_CLASS (PlantsCompilationTest)
    {
        public
        :
        TEST_METHOD(treesHaveVariantsOtherFormsDont)
        {
            PlantsModel model;
            model.variants = 4;
            Assert::AreEqual(ASizeT{1}, plantForms(model).size(), L"one sphere", LINE_INFO());
            Assert::AreEqual(1u, compilePlants(model, One<Float>()).variants, L"one of them", LINE_INFO());
            model.plant = treePreset(TreePreset::Birch);
            model.plant.form.tree.seed = TreeModel::MaxSeed - 1;
            const auto forms = plantForms(model);
            Assert::AreEqual(ASizeT{4}, forms.size(), L"four trees", LINE_INFO());
            Assert::AreEqual(4u, compilePlants(model, One<Float>()).variants, L"four of them", LINE_INFO());
            const int seeds[]{TreeModel::MaxSeed - 1, TreeModel::MaxSeed, 0, 1};
            for (auto index = Zero<ASizeT>(); index < forms.size(); ++index)
            {
                auto expected = model.plant.form;
                expected.tree.seed = seeds[index];
                Assert::IsTrue(expected == forms[index], L"by its seed alone", LINE_INFO());
            }
            // the storm is the landscape's
            model.plant.form.tree.condition.storm.speed = static_cast<Float>(50);
            Assert::IsTrue(plantForms(model)[0].tree.condition.storm == StormModel{}, L"no storm", LINE_INFO());
        }

        TEST_METHOD(handsItsPlacesOn)
        {
            PlantsModel model;
            model.seed = 9;
            model.density = static_cast<Float>(0.3);
            model.spacing = static_cast<Float>(1.5);
            model.leastSize = static_cast<Float>(0.4);
            model.mostSize = static_cast<Float>(2.5);
            model.lowest = static_cast<Float>(0.1);
            model.flattest = static_cast<Float>(3);
            model.steepest = static_cast<Float>(50);
            raytracer::PlantSpread expected;
            expected.seed = 9;
            expected.density = model.density;
            expected.spacing = model.spacing;
            expected.leastSize = model.leastSize;
            expected.mostSize = model.mostSize;
            expected.lowest = static_cast<Float>(0.1);
            expected.flattest = model.flattest;
            expected.steepest = model.steepest;
            expected.crownRadius = static_cast<Float>(0.7);
            Assert::IsTrue(expected == compilePlants(model, static_cast<Float>(0.7)), L"all", LINE_INFO());
        }

        TEST_METHOD(crownsReachAsFarAsTheirForm)
        {
            const auto sphere = compileForm(FormModel::of(FormKind::Sphere));
            // (by the corners of its bounds)
            Assert::AreEqual(
                std::sqrt(Two<Float>()) * Two<Float>(), crownRadius(*sphere, Float3(Two<Float>())),
                static_cast<Float>(1e-5), L"a sphere's", LINE_INFO()
            );
            raytracer::Resources resources;
            const auto tree = resources.getTree(compileTree(treePreset(TreePreset::Bush).form.tree));
            const auto radius = crownRadius(*tree.mesh, One<Float3>());
            auto farthest = Zero<Float>();
            for (const auto& vertex : tree.mesh->getVertices())
            {
                farthest = std::max(farthest, std::hypot(x(vertex), z(vertex)));
            }
            Assert::AreEqual(farthest, radius, static_cast<Float>(1e-5), L"a tree's leaves", LINE_INFO());
        }

        TEST_METHOD(namesAndMaterialsKeepThePlaces)
        {
            PlantsModel model;
            auto changed = model;
            changed.name = "stones";
            changed.plant.material.type = MaterialType::Metal;
            changed.plant.meshMaterials.emplace_back();
            Assert::IsTrue(samePlaces(model, changed), L"the same places", LINE_INFO());
            changed.density += One<Float>();
            Assert::IsFalse(samePlaces(model, changed), L"more of them", LINE_INFO());
            changed = model;
            changed.plant.form.kind = FormKind::Box;
            Assert::IsFalse(samePlaces(model, changed), L"another form", LINE_INFO());
        }
    };
}
