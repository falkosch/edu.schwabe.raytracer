#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS(FogModelTest)
    {
    public:
        TEST_METHOD(equalsItsCopy)
        {
            FogModel given;
            given.name = "mist";
            given.distance = static_cast<Float>(4);
            given.color = Color::grey(Half<Float>());
            given.shape = raytracer::FogShape::Ellipsoid;
            given.size = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(FogModel{} == FogModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(isWhiteEvenAndEverywhereByDefault)
        {
            const FogModel fog;
            Assert::IsTrue(fog.shape == raytracer::FogShape::Everywhere, L"everywhere", LINE_INFO());
            Assert::IsTrue(fog.color == Color{}, L"white", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), fog.anisotropy, L"scatters evenly", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), fog.wisps, L"no wisps", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), fog.falloffHeight, L"alike at every height", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(FogModel&)>> changes[]{
                {L"name", [](FogModel& fog) { fog.name = "smoke"; }},
                {L"distance", [](FogModel& fog) { fog.distance += One<Float>(); }},
                {L"color", [](FogModel& fog) { fog.color = Color::grey(Half<Float>()); }},
                {L"droplet size", [](FogModel& fog) { fog.dropletSize += One<Float>(); }},
                {L"anisotropy", [](FogModel& fog) { fog.anisotropy += Half<Float>(); }},
                {L"shape", [](FogModel& fog) { fog.shape = raytracer::FogShape::Box; }},
                {L"position x", [](FogModel& fog) { fog.position[0] += One<Float>(); }},
                {L"position y", [](FogModel& fog) { fog.position[1] += One<Float>(); }},
                {L"position z", [](FogModel& fog) { fog.position[2] += One<Float>(); }},
                {L"rotation x", [](FogModel& fog) { fog.rotation[0] += One<Float>(); }},
                {L"rotation y", [](FogModel& fog) { fog.rotation[1] += One<Float>(); }},
                {L"rotation z", [](FogModel& fog) { fog.rotation[2] += One<Float>(); }},
                {L"size x", [](FogModel& fog) { fog.size[0] += One<Float>(); }},
                {L"size y", [](FogModel& fog) { fog.size[1] += One<Float>(); }},
                {L"size z", [](FogModel& fog) { fog.size[2] += One<Float>(); }},
                {L"softness", [](FogModel& fog) { fog.softness += Half<Float>(); }},
                {L"form", [](FogModel& fog) { fog.form = FormModel::of(FormKind::Torus); }},
                {L"scale x", [](FogModel& fog) { fog.scale[0] += One<Float>(); }},
                {L"scale y", [](FogModel& fog) { fog.scale[1] += One<Float>(); }},
                {L"scale z", [](FogModel& fog) { fog.scale[2] += One<Float>(); }},
                {L"falloff height", [](FogModel& fog) { fog.falloffHeight += One<Float>(); }},
                {L"base height", [](FogModel& fog) { fog.baseHeight += One<Float>(); }},
                {L"wisps", [](FogModel& fog) { fog.wisps += Half<Float>(); }},
                {L"wisp size", [](FogModel& fog) { fog.wispSize += One<Float>(); }},
                {L"wisp seed", [](FogModel& fog) { ++fog.wispSeed; }},
            };
            for (const auto& [name, change] : changes)
            {
                FogModel changed;
                change(changed);
                Assert::IsFalse(changed == FogModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != FogModel{}, name, LINE_INFO());
            }
        }
    };
}
