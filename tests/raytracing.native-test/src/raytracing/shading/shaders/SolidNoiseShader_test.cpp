#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/SolidNoiseShader.h>

#include <algorithm>

namespace raytracer::test
{
    TEST_CLASS(SolidNoiseShaderTest)
    {
        [[nodiscard]] static SolidNoiseShader noise()
        {
            return {
                Float3(Two<Float>(), One<Float>(), Half<Float>()),
                OctaveNoise(11u, 4, Half<Float>(), NoiseShape::Smooth)
            };
        }

        // A hit at a point of the scene
        [[nodiscard]] static FacetIntersection hitAt(const ObjectShader& object, const Float4& point)
        {
            FacetIntersection hit;
            hit.vertex = oneW(point);
            hit.msVertex = oneW(object.toObjectSpace(zeroW(point)));
            return hit;
        }

        // Points along a line
        [[nodiscard]] static Float4 pointOf(const int index)
        {
            const auto step = Float4(
                static_cast<Float>(0.037), static_cast<Float>(0.053), static_cast<Float>(-0.021), Zero<Float>()
            );
            return step * Float4(static_cast<Float>(index));
        }

        // Turned and scaled unevenly about the origin
        static void place(SceneObject& object)
        {
            object.setForm(std::make_unique<Sphere>());
            object.scale(Float3(Two<Float>(), Half<Float>(), One<Float>()));
            object.rotate(Float3(static_cast<Float>(20), static_cast<Float>(35), static_cast<Float>(-50)));
        }

    public:
        TEST_METHOD(isAGreyOfTheNoise)
        {
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            const auto octaves = OctaveNoise(11u, 4, Half<Float>(), NoiseShape::Smooth);
            const auto perSize = Float4(Half<Float>(), One<Float>(), Two<Float>(), Zero<Float>());
            auto least = One<Float>();
            auto most = Zero<Float>();
            for (auto index = 0; index < 400; ++index)
            {
                const auto hit = hitAt(object, pointOf(index));
                const auto grey = noise().sample(object, hit);
                Assert::IsTrue(allTrue(grey == oneW(xxxx(grey))), L"grey", LINE_INFO());
                const auto value = w(octaves.at(hit.msVertex * perSize)) + Half<Float>();
                Assert::AreEqual(
                    std::clamp(value, Zero<Float>(), One<Float>()), x(grey), static_cast<Float>(1e-5), L"the noise's",
                    LINE_INFO()
                );
                least = std::min(least, x(grey));
                most = std::max(most, x(grey));
            }
            Assert::IsTrue(least < static_cast<Float>(0.2) && most > static_cast<Float>(0.8), L"contrast", LINE_INFO());
        }

        TEST_METHOD(knowsItsSlopeInTheScene)
        {
            // against the differences of its samples, on an object that is turned and scaled
            SceneObject object("ball");
            place(object);
            constexpr auto Step = static_cast<Float>(1.0 / 256.0);
            auto compared = 0;
            for (auto index = 1; index < 60; ++index)
            {
                const auto point = pointOf(index);
                const auto valueAt = [&](const Float4& offset)
                {
                    return x(noise().sample(object, hitAt(object, point + offset)));
                };
                if (const auto middle = valueAt(Zero<Float4>());
                    middle < static_cast<Float>(0.05) || middle > static_cast<Float>(0.95))
                {
                    continue; // cut off
                }
                const auto along = [&](const Float4& axis)
                {
                    return (valueAt(axis * Float4(Step)) - valueAt(-axis * Float4(Step))) / (Step + Step);
                };
                const auto expected = Float4(
                    along(OneX<Float4>()), along(OneY<Float4>()), along(OneZ<Float4>()), Zero<Float>()
                );
                const auto gradient = noise().gradient(object, hitAt(object, point));
                Assert::IsTrue(
                    length3(gradient - expected) < static_cast<Float>(0.02) * (One<Float>() + length3(expected)),
                    L"the slope", LINE_INFO()
                );
                ++compared;
            }
            Assert::IsTrue(compared > 40, L"most", LINE_INFO());
        }

        TEST_METHOD(whatIsSmallerThanTheRayIsGone)
        {
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            Assert::IsTrue(noise().takesWidth() && !noise().samplesImage(), L"by the ray's width", LINE_INFO());
            auto hit = hitAt(object, pointOf(5));
            hit.width = static_cast<Float>(1.5);
            Assert::AreEqual(Half<Float>(), x(noise().sample(object, hit)), L"its mean", LINE_INFO());
            Assert::IsTrue(allTrue(noise().gradient(object, hit) == Zero<Float4>()), L"flat", LINE_INFO());
        }
    };
}
