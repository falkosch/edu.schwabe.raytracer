#include "raytracing_tests.h"

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/TubeNoiseShader.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS(TubeNoiseShaderTest)
    {
        // Grooves of 0.3 x 0.8 on a tube of the radius 0.5
        [[nodiscard]] static TubeNoiseShader noise()
        {
            return {
                Float3(static_cast<Float>(0.3), static_cast<Float>(0.8), static_cast<Float>(0.3)), Half<Float>(),
                OctaveNoise(11u, 3, Half<Float>(), NoiseShape::Smooth)
            };
        }

        // A cylinder along y as long as its girth, so that v grows by one over a girth
        static void setTube(SceneObject& object, const Float radius)
        {
            object.setForm(std::make_unique<CappedCone>(One<Float>(), One<Float>()));
            object.scale(Float3(radius, Pi<Float>() * radius, radius));
        }

        // Where a ray towards the axis meets the tube of the radius: at the angle around it and the height in radii
        [[nodiscard]] static FacetIntersection
        hitOn(const SceneObject& object, const Float radius, const double angle, const double height)
        {
            const auto outwards = Float4(
                static_cast<Float>(std::cos(angle)), Zero<Float>(), static_cast<Float>(std::sin(angle)), Zero<Float>()
            );
            const auto start = outwards * Float4(Two<Float>() * radius)
                + OneY<Float4>() * Float4(static_cast<Float>(height) * radius) + OneW<Float4>();
            FacetIntersection hit;
            const auto distance = object.findNearestIntersection(
                RayCast(Ray(start, -outwards), Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)),
                nullptr, hit
            );
            Assert::AreEqual(radius, distance, static_cast<Float>(1e-4) * radius, L"on the tube", LINE_INFO());
            return hit;
        }

    public:
        TEST_METHOD(closesAroundTheTube)
        {
            SceneObject object("tube");
            setTube(object, Half<Float>());
            auto least = One<Float>();
            auto most = Zero<Float>();
            for (auto index = 0; index < 60; ++index)
            {
                const auto height = -2.9 + index * 0.1;
                const auto before = noise().sample(object, hitOn(object, Half<Float>(), Pi<double>() - 1e-4, height));
                const auto after = noise().sample(object, hitOn(object, Half<Float>(), Pi<double>() + 1e-4, height));
                Assert::IsTrue(allTrue(before == oneW(xxxx(before))), L"grey", LINE_INFO());
                Assert::AreEqual(x(before), x(after), static_cast<Float>(5e-3), L"no seam", LINE_INFO());
                const auto elsewhere = x(noise().sample(object, hitOn(object, Half<Float>(), index * 0.7, height)));
                least = min(least, elsewhere);
                most = max(most, elsewhere);
            }
            Assert::IsTrue(least < static_cast<Float>(0.25), L"dark", LINE_INFO());
            Assert::IsTrue(most > static_cast<Float>(0.75), L"bright", LINE_INFO());
        }

        TEST_METHOD(aThinnerTubeHasAsManyFeaturesAsMuchFinerAndLower)
        {
            SceneObject thick("thick");
            SceneObject thin("thin");
            setTube(thick, Half<Float>());
            setTube(thin, static_cast<Float>(0.05));
            for (auto index = 0; index < 60; ++index)
            {
                const auto onThick = hitOn(thick, Half<Float>(), index * 0.7, -2.9 + index * 0.1);
                const auto onThin = hitOn(thin, static_cast<Float>(0.05), index * 0.7, -2.9 + index * 0.1);
                Assert::AreEqual(
                    x(noise().sample(thick, onThick)), x(noise().sample(thin, onThin)), static_cast<Float>(2e-3),
                    L"the same pattern", LINE_INFO()
                );
                const auto slope = noise().gradient(thick, onThick);
                Assert::IsTrue(
                    length3(slope - noise().gradient(thin, onThin))
                        < static_cast<Float>(0.01) * (One<Float>() + length3(slope)),
                    L"as steep", LINE_INFO()
                );
            }
        }

        TEST_METHOD(knowsItsSlopeAlongTheTube)
        {
            // against the differences of its samples around the tube and along it
            SceneObject object("tube");
            setTube(object, Half<Float>());
            constexpr auto Step = 1.0 / 128;
            auto compared = 0;
            for (auto index = 0; index < 60; ++index)
            {
                const auto angle = index * 0.7 + 0.05;
                const auto height = -2.9 + index * 0.1;
                const auto valueAt = [&](const double turn, const double rise)
                {
                    return x(noise().sample(object, hitOn(object, Half<Float>(), angle + turn, height + rise)));
                };
                if (const auto middle = valueAt(0, 0);
                    middle < static_cast<Float>(0.05) || middle > static_cast<Float>(0.95))
                {
                    continue; // cut off
                }
                // (a step of the angle is as long as one of the height, both in radii of a half)
                const auto around = valueAt(Step, 0) - valueAt(-Step, 0);
                const auto along = valueAt(0, Step) - valueAt(0, -Step);
                const auto tangent = Float4(
                    static_cast<Float>(-std::sin(angle)), Zero<Float>(), static_cast<Float>(std::cos(angle)),
                    Zero<Float>()
                );
                const auto expected = (tangent * Float4(around) + OneY<Float4>() * Float4(along))
                    / Float4(static_cast<Float>(Step));
                const auto gradient = noise().gradient(object, hitOn(object, Half<Float>(), angle, height));
                Assert::IsTrue(
                    length3(gradient - expected) < static_cast<Float>(0.03) * (One<Float>() + length3(expected)),
                    L"the slope", LINE_INFO()
                );
                ++compared;
            }
            Assert::IsTrue(compared > 35, L"most", LINE_INFO());
        }

        TEST_METHOD(whatIsSmallerThanTheRayIsGone)
        {
            SceneObject object("tube");
            setTube(object, Half<Float>());
            Assert::IsTrue(noise().takesWidth() && !noise().samplesImage(), L"by the ray's width", LINE_INFO());
            auto hit = hitOn(object, Half<Float>(), 1, 0.3);
            hit.width = One<Float>();
            Assert::AreEqual(Half<Float>(), x(noise().sample(object, hit)), L"its mean", LINE_INFO());
            Assert::IsTrue(allTrue(noise().gradient(object, hit) == Zero<Float4>()), L"flat", LINE_INFO());
        }
    };
}
