#include "scenemodel_tests.h"

namespace scenemodel::test
{
    TEST_CLASS (LayerPlaceModelTest)
    {
        public
        :
        TEST_METHOD(liesEverywhereByDefault)
        {
            const auto place = LayerPlaceModel{};
            Assert::IsFalse(place.lowest || place.highest, L"no heights", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), place.flattest, L"from level ground", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(180), place.steepest, L"to ceilings", LINE_INFO());
            Assert::AreEqual(One<Float>(), place.cover, L"all of it", LINE_INFO());
            Assert::IsFalse(place.patched(), L"no patches", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::array<void (*)(LayerPlaceModel&), 10> changes{
                [](LayerPlaceModel& place) { place.lowest = One<Float>(); },
                [](LayerPlaceModel& place) { place.highest = One<Float>(); },
                [](LayerPlaceModel& place) { place.heightBlend = One<Float>(); },
                [](LayerPlaceModel& place) { place.flattest = One<Float>(); },
                [](LayerPlaceModel& place) { place.steepest = One<Float>(); },
                [](LayerPlaceModel& place) { place.slopeBlend = One<Float>(); },
                [](LayerPlaceModel& place) { place.cover = Half<Float>(); },
                [](LayerPlaceModel& place) { place.patchSize = One<Float>(); },
                [](LayerPlaceModel& place) { place.patchSoftness = One<Float>(); },
                [](LayerPlaceModel& place) { place.seed = 2; },
            };
            for (const auto change : changes)
            {
                LayerPlaceModel changed;
                change(changed);
                Assert::IsTrue(changed != LayerPlaceModel{}, L"another place", LINE_INFO());

                // as a layer's of a channel
                const auto layers = ChannelModel::layered(
                    {ChannelModel::normals(), ChannelModel::constant(Color::grey(Half<Float>()))}
                );
                auto moved = layers;
                moved.layers[1].place = changed;
                Assert::IsTrue(moved != layers, L"another channel", LINE_INFO());
            }
        }
    };
}
