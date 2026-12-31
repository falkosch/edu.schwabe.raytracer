#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/LightShade.h>
#include <raytracing/shading/fog/LightFluence.h>

#include <memory>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] Float4 pointAt(const double px, const double py, const double pz)
        {
            return Float4(static_cast<Float>(px), static_cast<Float>(py), static_cast<Float>(pz), One<Float>());
        }
    }

    TEST_CLASS(LightShadeTest)
    {
    public:
        // What lies higher than the map holds asks for itself
        TEST_METHOD(asksForWhatLiesHigher)
        {
            const auto top = static_cast<Float>(100);
            const LightShade shade(
                OneY<Float4>(), One<Float>(), [top](const Float3x8& points)
                {
                    return select(points.soaY < Float8(top), Half<Float8>(), One<Float8>());
                }, static_cast<Float>(50)
            );
            const auto at = [&shade](const double height)
            {
                return shade.at(OneY<Float4>() * Float4(static_cast<Float>(height)));
            };
            Assert::AreEqual(Half<Float>(), at(0.0), static_cast<Float>(1e-4), L"on the ground", LINE_INFO());
            Assert::AreEqual(Half<Float>(), at(60.0), static_cast<Float>(1e-4), L"below it", LINE_INFO());
            Assert::AreEqual(One<Float>(), at(150.0), static_cast<Float>(1e-4), L"above it", LINE_INFO());
        }

        // Linear between its texels: a share that grows along x across a beam from above comes back as it is, at any
        // height, and beyond the map's edge mirrored
        TEST_METHOD(givesTheShareAcrossTheBeam)
        {
            constexpr auto Texel = static_cast<Float>(0.5);
            constexpr auto Side = Texel * static_cast<Float>(LightShade::Resolution);
            const LightShade shade(OneY<Float4>(), Texel, [](const Float3x8& points)
            {
                return Half<Float8>() + points.soaX * Float8(One<Float>() / Side);
            });
            const auto expected = [](const double along)
            {
                return Half<Float>() + static_cast<Float>(along) / Side;
            };
            for (const auto along : {-100.0, -3.3, 0.0, 0.2, 57.9, 120.0})
            {
                for (const auto height : {-10.0, 0.0, 25.0})
                {
                    Assert::AreEqual(
                        expected(along), shade.at(pointAt(along, height, 11.0)), static_cast<Float>(1e-3), L"the share",
                        LINE_INFO()
                    );
                }
            }
            // the map reaches from -128 to 128
            Assert::AreEqual(
                shade.at(pointAt(120.0, 0.0, 5.0)), shade.at(pointAt(136.0, 0.0, 5.0)), static_cast<Float>(1e-3),
                L"mirrored", LINE_INFO()
            );
            Assert::AreEqual(
                shade.at(pointAt(50.0, 0.0, 5.0)), shade.at(pointAt(50.0 + 512.0, 0.0, 5.0)),
                static_cast<Float>(1e-3), L"and again", LINE_INFO()
            );
            Assert::AreEqual(Half<Float>(), shade.mean(), static_cast<Float>(1e-3), L"the mean", LINE_INFO());
        }

        // All points on a line towards the light have one share
        TEST_METHOD(isTheSameAlongTheBeam)
        {
            const auto direction = normalize3(Float4(One<Float>(), Half<Float>(), Two<Float>(), Zero<Float>()));
            const LightShade shade(direction, One<Float>(), [](const Float3x8& points)
            {
                return Half<Float8>() + points.soaY * Float8(static_cast<Float>(0.001));
            });
            const auto point = pointAt(12.0, 3.0, -7.0);
            for (const auto distance : {-40, 15, 90})
            {
                Assert::AreEqual(
                    shade.at(point), shade.at(point + direction * Float4(static_cast<Float>(distance))),
                    static_cast<Float>(1e-4), L"along the beam", LINE_INFO()
                );
            }
        }

        // The light that a fog scatters and that caustics take
        TEST_METHOD(dimsTheFluenceOfADirectionalLight)
        {
            LightInfo light;
            light.direction = OneY<Float4>();
            const auto fluence = [&]
            {
                return LightFluence::sample(
                    light, false, pointAt(1.0, 2.0, 3.0), Half<Float8>(), Half<Float8>(), Zero<Float8>(), Half<Float>()
                ).factor;
            };
            Assert::AreEqual(One<Float>(), fluence(), L"without", LINE_INFO());
            light.shade = std::make_shared<const LightShade>(light.direction, One<Float>(), [](const Float3x8&)
            {
                return Float8(static_cast<Float>(0.25));
            });
            Assert::AreEqual(static_cast<Float>(0.25), fluence(), static_cast<Float>(1e-5), L"with", LINE_INFO());
        }
    };
}
