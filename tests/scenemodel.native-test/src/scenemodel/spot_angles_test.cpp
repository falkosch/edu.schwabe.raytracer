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
            light.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            light.target = Zero<Float3>();
            light.spot.emitter = {
                SpotOutlineShape::Disc, static_cast<Float>(0.02),
                Float2(static_cast<Float>(0.04), static_cast<Float>(0.06))
            };
            light.spot.shutter = {
                SpotOutlineShape::Disc, static_cast<Float>(0.1),
                Float2(static_cast<Float>(0.2), static_cast<Float>(0.16))
            };
            light.spot.length = static_cast<Float>(0.2);
            return light;
        }

        static Float degrees(const Float tangent)
        {
            return std::atan(tangent) * static_cast<Float>(180) / Pi<Float>();
        }

        static void assertRange(const Float from, const Float to, const Float2& range, const wchar_t* what,
                                const Float tolerance = static_cast<Float>(1e-2))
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
            const auto radians = angle * Pi<Float>() / static_cast<Float>(180);
            const auto out = along * std::sin(radians) + spot.axis * std::cos(radians);
            const auto normal = spot.shutterNormal();
            const auto across = normalize3(along * dot3(normal, spot.axis) - spot.axis * dot3(normal, along));
            std::optional<Float2> range;
            constexpr int Steps = 2000;
            for (int step = 0; step <= Steps; ++step)
            {
                const auto position = NegativeOne<Float>() + Two<Float>() * static_cast<Float>(step) / Steps;
                const auto onShutter = across * (position * reach);
                if (!spot.withinShutter(spot.shutterCoordinates(onShutter), Zero<Float>())
                    || !(
                        spot.openingView(onShutter, -out, onShutter + out * static_cast<Float>(1e3)).factor
                        > Zero<Float>()
                    ))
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
                const auto reach = static_cast<Float>(0.15);
                const auto seen = [&](const Float angle) { return visible(spot, along, angle, reach); };
                const auto margin = static_cast<Float>(0.4);
                Assert::IsTrue(seen(angles->field[0] + margin) && seen(angles->field[1] - margin), what, LINE_INFO());
                Assert::IsFalse(seen(angles->field[0] - margin) || seen(angles->field[1] + margin), what, LINE_INFO());
                if (!angles->even)
                {
                    continue;
                }
                const auto& even = *angles->even;
                Assert::IsTrue(
                    even[0] >= angles->field[0] - static_cast<Float>(1e-3)
                        && even[1] <= angles->field[1] + static_cast<Float>(1e-3),
                    what, LINE_INFO()
                );
                const auto normal = spot.shutterNormal();
                const auto across = normalize3(along * dot3(normal, spot.axis) - spot.axis * dot3(normal, along));
                const auto inPlane = normalize3(along * dot3(normal, along) + spot.axis * dot3(normal, spot.axis));
                const auto slope = [&](const Float angle)
                {
                    const auto radians = angle * Pi<Float>() / static_cast<Float>(180);
                    const auto out = along * std::sin(radians) + spot.axis * std::cos(radians);
                    return dot3(out, across) / dot3(out, inPlane);
                };
                const auto inset = static_cast<Float>(0.02) * (even[1] - even[0]);
                const auto from = even[0] + inset;
                const auto to = even[1] - inset;
                const auto middle = Half<Float>() * (from + to);
                const auto share = (slope(middle) - slope(from)) / (slope(to) - slope(from));
                const auto first = seen(from);
                const auto last = seen(to);
                const auto between = seen(middle);
                Assert::IsTrue(first && last && between, what, LINE_INFO());
                for (const auto end : {0, 1})
                {
                    Assert::AreEqual(
                        (*first)[end] + share * ((*last)[end] - (*first)[end]), (*between)[end],
                        static_cast<Float>(4e-3), what, LINE_INFO()
                    );
                }
            }
        }

    public:
        TEST_METHOD(plainSpotsHaveTheirBeamAndField)
        {
            // tan = (shutter -+ emitter) / length on both sides
            const auto angles = spotAngles(compileSpot(spot()), 0);
            assertRange(
                -degrees(static_cast<Float>(0.6)), degrees(static_cast<Float>(0.6)), angles->field, L"the field"
            );
            assertRange(
                -degrees(static_cast<Float>(0.4)), degrees(static_cast<Float>(0.4)), *angles->even, L"the beam"
            );
            // a shutter smaller than the emitter: all of it shows in the middle
            auto wide = spot();
            wide.spot.emitter.radius = static_cast<Float>(0.15);
            const auto small = spotAngles(compileSpot(wide), 1);
            assertRange(
                -degrees(static_cast<Float>(1.25)), degrees(static_cast<Float>(1.25)), small->field, L"a wide field"
            );
            assertRange(
                -degrees(static_cast<Float>(0.25)), degrees(static_cast<Float>(0.25)), *small->even,
                L"the whole shutter"
            );
        }

        TEST_METHOD(rectanglesHaveTheirOwnAnglesAlongEachSide)
        {
            auto light = spot();
            light.spot.emitter.shape = SpotOutlineShape::Rectangle;
            light.spot.shutter.shape = SpotOutlineShape::Rectangle;
            const auto spot = compileSpot(light);
            assertRange(
                -degrees(static_cast<Float>(0.6)), degrees(static_cast<Float>(0.6)), spotAngles(spot, 0)->field,
                L"along u"
            );
            assertRange(
                -degrees(static_cast<Float>(0.55)), degrees(static_cast<Float>(0.55)), spotAngles(spot, 1)->field,
                L"along v"
            );
            assertRange(
                -degrees(static_cast<Float>(0.25)), degrees(static_cast<Float>(0.25)), *spotAngles(spot, 1)->even,
                L"the beam along v"
            );
        }

        TEST_METHOD(aLensImagesTheEmitter)
        {
            // the emitter's image tan = 0.02 / 0.2, its blur the shutter's 0.1 / 4
            auto light = spot();
            light.spot.focus = static_cast<Float>(4);
            const auto angles = spotAngles(compileSpot(light), 0);
            assertRange(
                -degrees(static_cast<Float>(0.125)), degrees(static_cast<Float>(0.125)), angles->field, L"the field"
            );
            assertRange(
                -degrees(static_cast<Float>(0.075)), degrees(static_cast<Float>(0.075)), *angles->even, L"the beam"
            );
        }

        TEST_METHOD(barnDoorsCutTheBeam)
        {
            // an opening of 0.5 x 0.04 at 0.1: along u it lets the whole field pass, along v it cuts it
            auto light = spot();
            light.spot.barnDoors =
                SpotBarnDoorsModel{Float2(Half<Float>(), static_cast<Float>(0.04)), static_cast<Float>(0.1)};
            const auto spot = compileSpot(light);
            assertRange(
                -degrees(static_cast<Float>(0.6)), degrees(static_cast<Float>(0.6)), spotAngles(spot, 0)->field,
                L"along u"
            );
            // from the emitter's end at -0.02, 0.3 behind the opening, past its edge at 0.02
            assertRange(
                -degrees(static_cast<Float>(0.04 / 0.3)),
                degrees(static_cast<Float>(0.04 / 0.3)), spotAngles(spot, 1)->field, L"along v"
            );
        }

        TEST_METHOD(tiltsLensesAndBarnDoorsTogetherMatchTheOpening)
        {
            for (const auto& tilt :
                 {Zero<Float2>(), Float2(static_cast<Float>(20), Zero<Float>()),
                  Float2(static_cast<Float>(-12), static_cast<Float>(18))})
            {
                for (const auto& focus : {std::optional<Float>{}, std::optional<Float>{Half<Float>()},
                                     std::optional<Float>{static_cast<Float>(5)}})
                {
                    for (const auto shape : {SpotOutlineShape::Disc, SpotOutlineShape::Rectangle})
                    {
                        auto light = spot();
                        light.spot.emitter.shape = shape;
                        light.spot.tilt = tilt;
                        light.spot.focus = focus;
                        assertMatchesOpening(light, L"without barn doors");
                        light.spot.barnDoors = SpotBarnDoorsModel{
                            Float2(static_cast<Float>(0.24), static_cast<Float>(0.1)), static_cast<Float>(0.12)
                        };
                        assertMatchesOpening(light, L"with barn doors");
                    }
                }
            }
        }

        TEST_METHOD(closedSpotsHaveNone)
        {
            auto light = spot();
            light.spot.shutter.radius = Zero<Float>();
            Assert::IsFalse(spotAngles(compileSpot(light), 0).has_value(), L"a closed shutter", LINE_INFO());
            light = spot();
            light.spot.length = Zero<Float>();
            Assert::IsFalse(spotAngles(compileSpot(light), 0).has_value(), L"a half space", LINE_INFO());
        }
    };
}
