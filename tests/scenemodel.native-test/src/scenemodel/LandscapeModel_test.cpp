#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (LandscapeModelTest)
    {
        public
        :
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(LandscapeModel&)>> changes[]{
                {L"seed", [](LandscapeModel& model) { ++model.seed; }},
                {L"size x", [](LandscapeModel& model) { model.size[0] += One<Float>(); }},
                {L"size z", [](LandscapeModel& model) { model.size[1] += One<Float>(); }},
                {L"height", [](LandscapeModel& model) { model.height += One<Float>(); }},
                {L"featureSize", [](LandscapeModel& model) { model.featureSize += One<Float>(); }},
                {L"roughness", [](LandscapeModel& model) { model.roughness += static_cast<Float>(0.1); }},
                {L"ridges", [](LandscapeModel& model) { model.ridges += static_cast<Float>(0.1); }},
                {L"warp", [](LandscapeModel& model) { model.warp += static_cast<Float>(0.1); }},
                {L"edge", [](LandscapeModel& model) { model.edge += One<Float>(); }},
                {L"erosion", [](LandscapeModel& model) { model.erosion += One<Float>(); }},
                {L"steepest", [](LandscapeModel& model) { model.steepest += One<Float>(); }},
                {L"depth", [](LandscapeModel& model) { model.depth += One<Float>(); }},
                {L"resolution", [](LandscapeModel& model) { ++model.resolution; }},
                {L"clearings", [](LandscapeModel& model) { model.clearings.emplace_back(); }},
                {L"cuts", [](LandscapeModel& model) { model.cuts.emplace_back(); }},
            };
            Assert::IsTrue(LandscapeModel(LandscapeModel{}) == LandscapeModel{}, L"a copy", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                LandscapeModel changed;
                change(changed);
                Assert::IsFalse(changed == LandscapeModel{}, name, LINE_INFO());
            }
        }
    };

    TEST_CLASS (ClearingModelTest)
    {
        public
        :
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(ClearingModel&)>> changes[]{
                {L"shape", [](ClearingModel& model) { model.shape = ClearingShape::Disc; }},
                {L"position x", [](ClearingModel& model) { model.position[0] += One<Float>(); }},
                {L"position z", [](ClearingModel& model) { model.position[1] += One<Float>(); }},
                {L"size x", [](ClearingModel& model) { model.size[0] += One<Float>(); }},
                {L"size z", [](ClearingModel& model) { model.size[1] += One<Float>(); }},
                {L"rotation", [](ClearingModel& model) { model.rotation += One<Float>(); }},
                {L"radius", [](ClearingModel& model) { model.radius += One<Float>(); }},
                {L"points", [](ClearingModel& model) { model.points.push_back(One<Float2>()); }},
                {L"objects", [](ClearingModel& model) { model.objects.emplace_back("house"); }},
                {L"margin", [](ClearingModel& model) { model.margin += One<Float>(); }},
                {L"blend", [](ClearingModel& model) { model.blend += One<Float>(); }},
                {L"height", [](ClearingModel& model) { model.height = Zero<Float>(); }},
            };
            Assert::IsTrue(ClearingModel(ClearingModel{}) == ClearingModel{}, L"a copy", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                ClearingModel changed;
                change(changed);
                Assert::IsFalse(changed == ClearingModel{}, name, LINE_INFO());
            }
        }
    };

    TEST_CLASS (LandscapeCutModelTest)
    {
        public
        :
        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(LandscapeCutModel&)>> changes[]{
                {L"shape", [](LandscapeCutModel& model) { model.shape = CutShape::Objects; }},
                {L"solid", [](LandscapeCutModel& model) { model.solid.count[1] = 2; }},
                {L"objects", [](LandscapeCutModel& model) { model.objects.emplace_back("house"); }},
                {L"margin", [](LandscapeCutModel& model) { model.margin += One<Float>(); }},
            };
            Assert::IsTrue(LandscapeCutModel(LandscapeCutModel{}) == LandscapeCutModel{}, L"a copy", LINE_INFO());
            for (const auto& [name, change] : changes)
            {
                LandscapeCutModel changed;
                change(changed);
                Assert::IsFalse(changed == LandscapeCutModel{}, name, LINE_INFO());
            }
        }
    };
}
