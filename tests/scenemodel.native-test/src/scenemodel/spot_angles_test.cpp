#include "scenemodel_tests.h"

#include <cmath>
#include <optional>

namespace scenemodel::test
{
    TEST_CLASS(SpotAnglesTest)
    {
        // A spot aimed down: a disc emitter of radius 0.02 0.2 behind a disc shutter of radius 0.1
        static LightModel spot()
        {
            LightModel light;
            light.type = LightType::Spot;
            light.position = Float3(0.f, 2.f, 0.f);
            light.target = Float3(0.f, 0.f, 0.f);
            light.spot.emitter = {SpotOutlineShape::Disc, 0.02f, Float2(0.04f, 0.06f)};
            light.spot.shutter = {SpotOutlineShape::Disc, 0.1f, Float2(0.2f, 0.16f)};
            light.spot.length = 0.2f;
            return light;
        }

        static Float degrees(const Float tangent)
        {
            return std::atan(tangent) * 180.f / Pi<Float>();
        }

        static void assertRange(const Float from, const Float to, const Float2& range, const wchar_t* what,
                                const Float tolerance = 1e-2f)
        {
            Assert::AreEqual(from, x(range), tolerance, what, LINE_INFO());
            Assert::AreEqual(to, y(range), tolerance, what, LINE_INFO());
        }

        // The positions on the shutter (from -1 to 1 of its reach along the plane of the axis and the side) that light
        // passes which leaves in that plane at the angle from the axis, by the opening as far away eyes see it
        static std::optional<Float2> visible(
            const raytracer::SpotLightGeometry& spot, const Float4& along, const Float angle, const Float reach
        )
        {
            const auto radians = angle * Pi<Float>() / 180.f;
            const auto out = along * std::sin(radians) + spot.axis * std::cos(radians);
            const auto normal = spot.shutterNormal();
            const auto across = normalize3(along * dot3(normal, spot.axis) - spot.axis * dot3(normal, along));
            std::optional<Float2> range;
            constexpr int Steps = 2000;
            for (int step = 0; step <= Steps; ++step)
            {
                const auto position = -1.f + 2.f * static_cast<Float>(step) / Steps;
                const auto onShutter = across * (position * reach);
                if (!spot.withinShutter(spot.shutterCoordinates(onShutter), 0.f)
                    || !(spot.openingView(onShutter, -out, onShutter + out * 1e3f).factor > 0.f))
                {
                    continue;
                }
                range = Float2(range ? x(*range) : position, position);
            }
            return range;
        }

        // spotAngles against the opening seen from far away: light just inside the field, none just outside it; within
        // the even light the visible range's ends are linear in the slope against the shutter
        static void assertMatchesOpening(const LightModel& light, const wchar_t* what)
        {
            const auto spot = compileSpot(light);
            for (const auto side : {ASizeT{0}, ASizeT{1}})
            {
                const auto& along = side == 0 ? spot.tangentU : spot.tangentV;
                const auto angles = spotAngles(spot, side);
                Assert::IsTrue(angles.has_value(), what, LINE_INFO());
                const auto reach = 0.15f;
                const auto seen = [&](const Float angle) { return visible(spot, along, angle, reach); };
                const auto margin = 0.4f;
                Assert::IsTrue(seen(angles->field[0] + margin) && seen(angles->field[1] - margin), what, LINE_INFO());
                Assert::IsFalse(seen(angles->field[0] - margin) || seen(angles->field[1] + margin), what, LINE_INFO());
                if (!angles->even)
                {
                    continue;
                }
                const auto& even = *angles->even;
                Assert::IsTrue(even[0] >= angles->field[0] - 1e-3f && even[1] <= angles->field[1] + 1e-3f, what,
                               LINE_INFO());
                const auto normal = spot.shutterNormal();
                const auto across = normalize3(along * dot3(normal, spot.axis) - spot.axis * dot3(normal, along));
                const auto inPlane = normalize3(along * dot3(normal, along) + spot.axis * dot3(normal, spot.axis));
                const auto slope = [&](const Float angle)
                {
                    const auto radians = angle * Pi<Float>() / 180.f;
                    const auto out = along * std::sin(radians) + spot.axis * std::cos(radians);
                    return dot3(out, across) / dot3(out, inPlane);
                };
                const auto inset = 0.02f * (even[1] - even[0]);
                const auto from = even[0] + inset;
                const auto to = even[1] - inset;
                const auto middle = 0.5f * (from + to);
                const auto share = (slope(middle) - slope(from)) / (slope(to) - slope(from));
                const auto first = seen(from);
                const auto last = seen(to);
                const auto between = seen(middle);
                Assert::IsTrue(first && last && between, what, LINE_INFO());
                for (const auto end : {0, 1})
                {
                    Assert::AreEqual((*first)[end] + share * ((*last)[end] - (*first)[end]), (*between)[end], 4e-3f,
                                     what, LINE_INFO());
                }
            }
        }

    public:
        TEST_METHOD(plainSpotsHaveTheirBeamAndField)
        {
            // tan = (shutter -+ emitter) / length on both sides
            const auto angles = spotAngles(compileSpot(spot()), 0);
            assertRange(-degrees(0.6f), degrees(0.6f), angles->field, L"the field");
            assertRange(-degrees(0.4f), degrees(0.4f), *angles->even, L"the beam");
            // a shutter smaller than the emitter: all of it shows in the middle
            auto wide = spot();
            wide.spot.emitter.radius = 0.15f;
            const auto small = spotAngles(compileSpot(wide), 1);
            assertRange(-degrees(1.25f), degrees(1.25f), small->field, L"a wide field");
            assertRange(-degrees(0.25f), degrees(0.25f), *small->even, L"the whole shutter");
        }

        TEST_METHOD(rectanglesHaveTheirOwnAnglesAlongEachSide)
        {
            auto light = spot();
            light.spot.emitter.shape = SpotOutlineShape::Rectangle;
            light.spot.shutter.shape = SpotOutlineShape::Rectangle;
            const auto spot = compileSpot(light);
            assertRange(-degrees(0.6f), degrees(0.6f), spotAngles(spot, 0)->field, L"along u");
            assertRange(-degrees(0.55f), degrees(0.55f), spotAngles(spot, 1)->field, L"along v");
            assertRange(-degrees(0.25f), degrees(0.25f), *spotAngles(spot, 1)->even, L"the beam along v");
        }

        TEST_METHOD(aLensImagesTheEmitter)
        {
            // the emitter's image tan = 0.02 / 0.2, its blur the shutter's 0.1 / 4
            auto light = spot();
            light.spot.focus = 4.f;
            const auto angles = spotAngles(compileSpot(light), 0);
            assertRange(-degrees(0.125f), degrees(0.125f), angles->field, L"the field");
            assertRange(-degrees(0.075f), degrees(0.075f), *angles->even, L"the beam");
        }

        TEST_METHOD(barnDoorsCutTheBeam)
        {
            // an opening of 0.5 x 0.04 at 0.1: along u it lets the whole field pass, along v it cuts it
            auto light = spot();
            light.spot.barnDoors = SpotBarnDoorsModel{Float2(0.5f, 0.04f), 0.1f};
            const auto spot = compileSpot(light);
            assertRange(-degrees(0.6f), degrees(0.6f), spotAngles(spot, 0)->field, L"along u");
            // from the emitter's end at -0.02, 0.3 behind the opening, past its edge at 0.02
            assertRange(-degrees(0.04f / 0.3f), degrees(0.04f / 0.3f), spotAngles(spot, 1)->field, L"along v");
        }

        TEST_METHOD(tiltsLensesAndBarnDoorsTogetherMatchTheOpening)
        {
            for (const auto& tilt : {Float2(0.f, 0.f), Float2(20.f, 0.f), Float2(-12.f, 18.f)})
            {
                for (const auto& focus : {std::optional<Float>{}, std::optional<Float>{0.5f},
                                     std::optional<Float>{5.f}})
                {
                    for (const auto shape : {SpotOutlineShape::Disc, SpotOutlineShape::Rectangle})
                    {
                        auto light = spot();
                        light.spot.emitter.shape = shape;
                        light.spot.tilt = tilt;
                        light.spot.focus = focus;
                        assertMatchesOpening(light, L"without barn doors");
                        light.spot.barnDoors = SpotBarnDoorsModel{Float2(0.24f, 0.1f), 0.12f};
                        assertMatchesOpening(light, L"with barn doors");
                    }
                }
            }
        }

        TEST_METHOD(closedSpotsHaveNone)
        {
            auto light = spot();
            light.spot.shutter.radius = 0.f;
            Assert::IsFalse(spotAngles(compileSpot(light), 0).has_value(), L"a closed shutter", LINE_INFO());
            light = spot();
            light.spot.length = 0.f;
            Assert::IsFalse(spotAngles(compileSpot(light), 0).has_value(), L"a half space", LINE_INFO());
        }
    };
}
