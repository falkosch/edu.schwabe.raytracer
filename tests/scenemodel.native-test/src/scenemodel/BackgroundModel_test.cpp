#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the rotation
    TEST_CLASS (BackgroundModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            BackgroundModel given;
            given.kind = BackgroundKind::Environment;
            given.texture = "sunny_sky.hdr";
            given.rotation = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            given.brightness = Two<Float>();
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(BackgroundModel{} == BackgroundModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(anImageASkyAndAColourThatSaysSoAreEnvironmentLights)
        {
            BackgroundModel background;
            Assert::IsFalse(background.isEnvironmentLight(), L"a colour", LINE_INFO());
            background.environmentLight = true;
            Assert::IsTrue(background.isEnvironmentLight(), L"a colour as one", LINE_INFO());
            background.environmentLight = false;
            background.kind = BackgroundKind::Environment;
            Assert::IsTrue(background.isEnvironmentLight(), L"an image", LINE_INFO());
            background.kind = BackgroundKind::Sky;
            Assert::IsTrue(background.isEnvironmentLight(), L"a sky", LINE_INFO());
        }

        // A sky has air, and so a sun and light, unless it says no: space lights as a colour does, where it says so
        TEST_METHOD(aSkyWithoutAirIsALightWhereItSaysSo)
        {
            BackgroundModel background;
            Assert::IsFalse(background.hasAir(), L"a colour", LINE_INFO());
            background.kind = BackgroundKind::Sky;
            Assert::IsTrue(background.hasAir(), L"a sky", LINE_INFO());
            background.air = false;
            Assert::IsFalse(background.hasAir(), L"space", LINE_INFO());
            Assert::IsFalse(background.isEnvironmentLight(), L"no light", LINE_INFO());
            background.environmentLight = true;
            Assert::IsTrue(background.isEnvironmentLight(), L"a light", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(BackgroundModel&)>> changes[]{
                {L"kind", [](BackgroundModel& background) { background.kind = BackgroundKind::Environment; }},
                {L"texture", [](BackgroundModel& background) { background.texture = "sky"; }},
                {L"projection",
                 [](BackgroundModel& background)
                 {
                     background.projection = raytracer::EnvironmentProjection::LatitudeLongitude;
                 }},
                {L"horizon radius", [](BackgroundModel& background) { background.horizonRadius += One<Float>(); }},
                {L"rotation x", [](BackgroundModel& background) { background.rotation[0] += One<Float>(); }},
                {L"rotation y", [](BackgroundModel& background) { background.rotation[1] += One<Float>(); }},
                {L"rotation z", [](BackgroundModel& background) { background.rotation[2] += One<Float>(); }},
                {L"brightness", [](BackgroundModel& background) { background.brightness += One<Float>(); }},
                {L"color", [](BackgroundModel& background) { background.color = Color::grey(One<Float>()); }},
                {L"environment light", [](BackgroundModel& background) { background.environmentLight = true; }},
                {L"latitude", [](BackgroundModel& background) { background.latitude += One<Float>(); }},
                {L"day", [](BackgroundModel& background) { background.day += One<Float>(); }},
                {L"time", [](BackgroundModel& background) { background.time += One<Float>(); }},
                {L"axial tilt", [](BackgroundModel& background) { background.axialTilt += One<Float>(); }},
                {L"north", [](BackgroundModel& background) { background.north += One<Float>(); }},
                {L"turbidity", [](BackgroundModel& background) { background.turbidity += One<Float>(); }},
                {L"ground", [](BackgroundModel& background) { background.ground = Color::grey(One<Float>()); }},
                {L"air", [](BackgroundModel& background) { background.air = false; }},
                {L"sun", [](BackgroundModel& background) { background.sun.temperature = static_cast<Float>(4000); }},
                {L"suns", [](BackgroundModel& background) { background.suns.emplace_back(); }},
                {L"bodies", [](BackgroundModel& background) { background.bodies.emplace_back(); }},
                {L"stars", [](BackgroundModel& background) { background.stars.emplace(); }},
                {L"airglow", [](BackgroundModel& background) { background.airglow = Two<Float>(); }},
                {L"clouds", [](BackgroundModel& background) { background.clouds.emplace_back(); }},
                {L"portals", [](BackgroundModel& background) { background.portals.emplace_back(); }},
            };
            for (const auto& [name, change] : changes)
            {
                BackgroundModel changed;
                change(changed);
                Assert::IsFalse(changed == BackgroundModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != BackgroundModel{}, name, LINE_INFO());
            }
        }

        TEST_METHOD(differsByEveryMemberOfItsStars)
        {
            const std::pair<const wchar_t*, std::function<void(StarsModel&)>> changes[]{
                {L"seed", [](StarsModel& stars) { ++stars.seed; }},
                {L"brightness", [](StarsModel& stars) { stars.brightness += One<Float>(); }},
                {L"galaxy", [](StarsModel& stars) { stars.galaxy = Half<Float>(); }},
                {L"galaxy tilt", [](StarsModel& stars) { stars.galaxyTilt += One<Float>(); }},
                {L"galaxy node", [](StarsModel& stars) { stars.galaxyNode += One<Float>(); }},
                {L"galaxy centre", [](StarsModel& stars) { stars.galaxyCenter += One<Float>(); }},
            };
            BackgroundModel given;
            given.stars.emplace();
            for (const auto& [name, change] : changes)
            {
                auto changed = given;
                Assert::IsTrue(changed == given, L"equal", LINE_INFO());
                change(*changed.stars);
                Assert::IsFalse(changed == given, name, LINE_INFO());
            }
        }
    };
}
