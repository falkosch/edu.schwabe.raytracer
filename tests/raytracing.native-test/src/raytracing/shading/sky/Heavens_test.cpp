#include "raytracing_tests.h"

#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <memory>

namespace raytracer::test
{
    TEST_CLASS(HeavensTest)
    {
        [[nodiscard]] static sky::CelestialBody
        body(const Float reflectance, const Float radius, const Float4& direction, const Float distance = One<Float>())
        {
            sky::BodyLook look;
            look.color = zeroW(Float4(reflectance));
            return sky::CelestialBody(
                look, std::make_shared<const WispNoise>(look.seed), direction, radius, Identity<MFloat4x4>(),
                {{-direction, nullptr}}, One<Float>(), distance
            );
        }

        [[nodiscard]] static sky::PlacedStars stars()
        {
            return {std::make_shared<const sky::StarField>(3, One<Float>()), Identity<MFloat4x4>(), One<Float>()};
        }

    public:
        TEST_METHOD(theNearestBodyHidesTheOthersAndTheStars)
        {
            const SpectralContext context{spectral::LAMBDA_MIN + static_cast<Float>(20)};
            const auto ahead = -OneZ<Float4>();
            const auto small = static_cast<Float>(0.01);
            const auto large = static_cast<Float>(0.05);
            const auto closer = body(static_cast<Float>(0.1), small, ahead);
            const auto farther = body(Half<Float>(), large, ahead);
            const sky::Heavens both(stars(), {closer, farther});
            const auto seen = [&](const sky::Heavens& heavens, const Float4& direction, const bool gathers = false)
            {
                return heavens.radiance({direction, context, static_cast<Float>(1e-3), gathers});
            };
            const auto between =
                normalize3(Float4(static_cast<Float>(0.03), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()));
            const auto beside = normalize3(Float4(Half<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()));
            Assert::IsTrue(
                allTrue(seen(both, ahead) == seen(sky::Heavens(std::nullopt, {closer}), ahead)), L"the near one",
                LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(seen(both, between) == seen(sky::Heavens(std::nullopt, {farther}), between)), L"the far one",
                LINE_INFO()
            );
            const sky::Heavens onlyStars(stars());
            Assert::IsTrue(allTrue(seen(both, beside) == seen(onlyStars, beside)), L"the stars", LINE_INFO());
            Assert::IsTrue(
                allTrue(seen(both, ahead, true) == seen(onlyStars, ahead, true)), L"the glow alone to rays that gather",
                LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), both.passes(between, Zero<Float>()), L"hidden", LINE_INFO());
            Assert::AreEqual(One<Float>(), both.passes(beside, Zero<Float>()), L"free", LINE_INFO());
        }

        // A sun at a distance is hidden by what stands nearer alone
        TEST_METHOD(whatStandsFartherHidesNothing)
        {
            const auto ahead = -OneZ<Float4>();
            const auto radius = static_cast<Float>(0.01);
            const auto grey = Half<Float>();
            const auto closer = static_cast<Float>(3);
            const sky::Heavens heavens(
                std::nullopt,
                {body(grey, radius, ahead, closer), body(grey, radius, OneX<Float4>(), static_cast<Float>(9))}
            );
            const auto passes = [&](const Float4& direction, const double distance)
            {
                return heavens.passes(direction, Zero<Float>(), static_cast<Float>(distance));
            };
            Assert::AreEqual(Zero<Float>(), passes(ahead, 5), L"behind the near one", LINE_INFO());
            Assert::AreEqual(One<Float>(), passes(ahead, 2), L"before it", LINE_INFO());
            Assert::AreEqual(One<Float>(), passes(OneX<Float4>(), 5), L"before the far one", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), passes(OneX<Float4>(), 10), L"behind it", LINE_INFO());
        }

        TEST_METHOD(manyBodiesAreFound)
        {
            // more than one block of lanes, each where it stands
            std::vector<sky::CelestialBody> bodies;
            constexpr auto Count = 11;
            const auto directionOf = [](const int index)
            {
                const auto turn = static_cast<Float>(0.5) * static_cast<Float>(index);
                return Float4(std::sin(turn), Zero<Float>(), std::cos(turn), Zero<Float>());
            };
            for (auto index = 0; index < Count; ++index)
            {
                bodies.push_back(body(Half<Float>(), static_cast<Float>(0.02), directionOf(index)));
            }
            const sky::Heavens heavens(std::nullopt, std::move(bodies));
            for (auto index = 0; index < Count; ++index)
            {
                Assert::AreEqual(Zero<Float>(), heavens.passes(directionOf(index), Zero<Float>()), L"there",
                                 LINE_INFO());
            }
            Assert::AreEqual(One<Float>(), heavens.passes(OneY<Float4>(), Zero<Float>()), L"none above", LINE_INFO());
            Assert::IsTrue(sky::Heavens{}.empty() && !heavens.empty(), L"empty", LINE_INFO());
        }
    };
}
