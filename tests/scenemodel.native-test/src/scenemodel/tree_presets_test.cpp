#include "scenemodel_tests.h"

#include <filesystem>

#include <raytracing/geometry/forms/tree/grow_tree.h>
#include <scenemodel/tree_compilation.h>

namespace scenemodel::test
{
    TEST_CLASS (TreePresetsTest)
    {
        public
        :
        TEST_METHOD(theDefaultTreeIsTheBroadleaf)
        {
            Assert::IsTrue(treePreset(TreePreset::Broadleaf).form == FormModel::of(FormKind::Tree), L"it", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, TreeModel{}.branches.size(), L"limbs and twigs", LINE_INFO());
        }

        TEST_METHOD(theLeavesAreMeasuredWhereTheDataIs)
        {
            // (the tests start outside the data directory: a picked colour and its share)
            const auto picked = treePreset(TreePreset::Conifer).meshMaterials.at(0).material;
            Assert::IsFalse(picked.twoSided(), L"without the files", LINE_INFO());
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            for (const auto preset : {TreePreset::Broadleaf, TreePreset::Conifer, TreePreset::Birch, TreePreset::Bush,
                                      TreePreset::Fern, TreePreset::Grass})
            {
                const auto leaves = treePreset(preset).meshMaterials.at(0).material;
                Assert::IsTrue(leaves.twoSided(), L"what passes", LINE_INFO());
                // broad leaves shine, over what they reflect below their surface
                const auto broad = preset != TreePreset::Conifer && preset != TreePreset::Grass;
                Assert::AreEqual(broad, leaves.glossy(), L"a sheen", LINE_INFO());
                Assert::AreEqual(
                    broad, leaves.color.spectrum->file.ends_with("-body"), L"without the surface's own", LINE_INFO()
                );
                Assert::IsTrue(treePreset(preset) == treePreset(preset), L"the same each time", LINE_INFO());
                Assert::IsTrue(treePreset(preset).form.tree == treePresetForm(preset), L"its form", LINE_INFO());
                Assert::IsTrue(leaves.color.space == ColorSpace::Spectrum, L"what it reflects", LINE_INFO());
                Assert::IsTrue(leaves.transmitted->space == ColorSpace::Spectrum, L"measured too", LINE_INFO());
            }
            std::filesystem::current_path(previous);
        }

        TEST_METHOD(eachKindGrowsWhole)
        {
            for (const auto preset : {TreePreset::Broadleaf, TreePreset::Conifer, TreePreset::Birch, TreePreset::Bush,
                                      TreePreset::Fern, TreePreset::Grass})
            {
                const auto plant = treePreset(preset);
                Assert::IsTrue(plant.form.kind == FormKind::Tree, L"a tree", LINE_INFO());
                Assert::AreEqual(std::string{TreeModel::LeavesMaterial}, plant.meshMaterials.at(0).name, L"its leaves",
                                 LINE_INFO());
                Assert::IsTrue(plant.meshMaterials[0].material.type == MaterialType::Translucent, L"let light through",
                               LINE_INFO());
                raytracer::Resources resources;
                const auto tree = resources.getTree(compileTree(plant.form.tree));
                Assert::IsFalse(tree.limited, L"nothing left out", LINE_INFO());
                Assert::IsTrue(tree.leaves > Zero<UInt_32>(), L"with leaves", LINE_INFO());
                // (branches reach beyond the trunk's tip, a frond bends far below its length)
                const auto height = y(tree.mesh->getBounding().maximum);
                Assert::IsTrue(
                    height > static_cast<Float>(0.3) * plant.form.tree.height
                    && height < Two<Float>() * plant.form.tree.height,
                    L"about its height", LINE_INFO()
                );
            }
        }
    };
}
