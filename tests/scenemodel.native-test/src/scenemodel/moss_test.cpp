#include "scenemodel_tests.h"

#include <scenemodel/moss.h>

namespace scenemodel::test
{
    TEST_CLASS (MossTest)
    {
        public
        :
        TEST_METHOD(dryWoodAndWhatIsNotDiffuseStaysAsItIs)
        {
            const auto bark = treePreset(TreePreset::Conifer).material;
            Assert::IsTrue(mossy(bark, Zero<Float>(), Half<Float>(), 1) == bark, L"none", LINE_INFO());
            MaterialModel glass;
            glass.type = MaterialType::Dielectric;
            Assert::IsTrue(mossy(glass, One<Float>(), Half<Float>(), 1) == glass, L"glass", LINE_INFO());
        }

        TEST_METHOD(liesOverTheBarkAndItsBumps)
        {
            const auto bark = treePreset(TreePreset::Conifer).material;
            Assert::IsTrue(bark.bumpy(), L"grooves", LINE_INFO());
            auto steepest = Zero<Float>();
            for (const auto cover : {0.1, 0.5, 1.0, 2.0})
            {
                const auto mossed = mossy(bark, static_cast<Float>(cover), Half<Float>(), 3);
                Assert::AreEqual(bark.bumpHeight, mossed.bumpHeight, L"the bark's height", LINE_INFO());
                for (const auto channel : {MaterialChannel::Diffusion, MaterialChannel::Bump})
                {
                    const auto layers = mossed.effectiveChannel(channel);
                    Assert::IsTrue(layers.kind == ChannelKind::Layers && layers.layers.size() == 2, L"a layer",
                                   LINE_INFO());
                    Assert::IsTrue(layers.layers[0] == bark.effectiveChannel(channel), L"over its own", LINE_INFO());
                    const auto& place = layers.layers[1].place;
                    Assert::AreEqual(min(static_cast<Float>(cover), One<Float>()), place.cover, L"cover",
                                     LINE_INFO());
                    Assert::IsTrue(place.steepest < static_cast<Float>(100), L"what faces up", LINE_INFO());
                    steepest = max(steepest, place.steepest);
                    Assert::IsTrue(place.steepest == steepest, L"further and further down", LINE_INFO());
                    Assert::AreEqual(3, place.seed, L"its patches", LINE_INFO());
                }
            }
        }

        TEST_METHOD(givesSmoothWoodBumpsOfItsOwn)
        {
            const auto mossed = mossy(MaterialModel{}, Half<Float>(), Two<Float>(), 1);
            Assert::IsTrue(mossed.bumpHeight > Zero<Float>() && mossed.bumpy(), L"cushions", LINE_INFO());
        }
    };
}
