#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/BumpShader.h>
#include <raytracing/shading/shaders/HDRImageChannelShader.h>
#include <raytracing/shading/shaders/HDRImageShader.h>
#include <raytracing/shading/shaders/SolidNoiseShader.h>

namespace raytracer::test
{
    TEST_CLASS(BumpShaderTest)
    {
        using MaterialShader = ObjectShader::MaterialShader;

        static constexpr auto Tolerance = static_cast<Float>(1e-4);

        // A height by a function of the hit, which doesn't know its slope
        template <typename Function>
        struct HeightShader final : MaterialShader
        {
            Function function;

            explicit HeightShader(Function functionIn) noexcept : function(functionIn)
            {
            }

            [[nodiscard]] Float4 sample(const ObjectShader&, const FacetIntersection& hit) const noexcept override
            {
                return Float4(function(hit));
            }
        };

        template <typename Function>
        [[nodiscard]] static std::unique_ptr<const MaterialShader> heights(Function function)
        {
            return std::make_unique<HeightShader<Function>>(function);
        }

        // Another shader's values without its slope
        [[nodiscard]] static std::unique_ptr<const MaterialShader> samplesOf(const MaterialShader& shader)
        {
            return std::make_unique<Resources::MultiplyByConstMaterialShader>(One<Float4>(), shader);
        }

        [[nodiscard]] static std::unique_ptr<const SolidNoiseShader> noise(const Float3& sizes)
        {
            return std::make_unique<const SolidNoiseShader>(
                sizes, OctaveNoise(11u, 3, Half<Float>(), NoiseShape::Smooth)
            );
        }

        // The hit of a ray from outside towards the object's middle
        [[nodiscard]] static SceneIntersection hitFrom(const SceneObject& object, const Float4& towards)
        {
            SceneIntersection hit;
            const auto ray = RayCast(
                Ray(oneW(towards * Float4(static_cast<Float>(10))), -towards), cullingOrientationToMask(Zero<Int>()),
                Zero<Size2>(), static_cast<Float>(100)
            );
            Assert::IsTrue(
                object.findNearestIntersection(ray, nullptr, hit) < ray.maxDistance, L"a hit", LINE_INFO()
            );
            return hit;
        }

        [[nodiscard]] static Float4 direction(const double x, const double y, const double z)
        {
            return normalize3(
                Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>())
            );
        }

        // Directions all around, but for the poles, where a sphere's texture coordinates turn at once
        [[nodiscard]] static Float4 around(const int index)
        {
            const auto angle = 0.3 + index * 2.4;
            return direction(std::cos(angle), index % 9 * 0.2 - 0.8, std::sin(angle));
        }

        static void assertAlike(
            const Float4& expected, const Float4& actual, const double tolerance, const wchar_t* const what
        )
        {
            const auto text = std::format(L"{}: {} apart", what, length3(expected - actual));
            Assert::IsTrue(length3(expected - actual) < static_cast<Float>(tolerance), text.c_str(), LINE_INFO());
        }

        // An image of waves, the same all around, whose grey is a smooth function of u and v
        [[nodiscard]] static std::unique_ptr<const HDRImage> waves()
        {
            auto image = std::make_unique<HDRImage>(Size2(256, 128));
            for (auto row = Zero<ASizeT>(); row < 128; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < 256; ++column)
                {
                    const auto u = (static_cast<double>(column) + 0.5) / 256;
                    const auto v = (static_cast<double>(row) + 0.5) / 128;
                    const auto value = 0.5 + 0.25 * std::sin(6.283185307 * 3 * u) * std::cos(6.283185307 * 2 * v);
                    image->getData()[row * 256 + column] = HDRImage::VectorType(static_cast<float>(value));
                }
            }
            return image;
        }

    public:
        TEST_METHOD(tiltsTheNormalAgainstTheSlope)
        {
            // y = x / 4 on level ground
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            const auto shader = BumpShader(
                heights([](const FacetIntersection& hit) { return x(hit.vertex); }), static_cast<Float>(0.25)
            );
            auto hit = hitFrom(object, OneY<Float4>());
            hit.surfaceNormal = OneY<Float4>();
            hit.smoothedNormal = OneY<Float4>();
            assertAlike(direction(-0.25, 1, 0), shader.sample(object, hit), 1e-3, L"y = x / 4");
        }

        TEST_METHOD(anyShaderIsAHeight)
        {
            // a noise by its own slope and by its samples alone; on the scene's lengths as on the object's
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            object.scale(Float3(Two<Float>(), One<Float>(), OneHalf<Float>()));
            object.rotate(Float3(static_cast<Float>(20), static_cast<Float>(35), Zero<Float>()));
            const auto solid = noise(Float3(One<Float>(), Two<Float>(), OneHalf<Float>()));
            constexpr auto Height = static_cast<Float>(0.2);
            const auto exact = BumpShader(noise(Float3(One<Float>(), Two<Float>(), OneHalf<Float>())), Height);
            const auto sampled = BumpShader(samplesOf(*solid), Height);
            auto bent = 0;
            for (auto index = 0; index < 60; ++index)
            {
                const auto hit = hitFrom(object, around(index));
                const auto grey = x(solid->sample(object, hit));
                if (grey < static_cast<Float>(0.02) || grey > static_cast<Float>(0.98))
                {
                    continue; // cut off, which the noise's own slope isn't
                }
                const auto normal = exact.sample(object, hit);
                Assert::AreEqual(One<Float>(), length3(normal), Tolerance, L"its length", LINE_INFO());
                assertAlike(normal, sampled.sample(object, hit), 0.02, L"by its samples");
                bent += dot3(normal, hit.smoothedNormal) < static_cast<Float>(0.999) ? 1 : 0;
            }
            Assert::IsTrue(bent > 30, L"it bends", LINE_INFO());
        }

        TEST_METHOD(anImageIsAHeight)
        {
            // by its texels and by its samples around the hit, on the forms and on one put together from two
            const auto texels = waves();
            const auto& image = *texels;
            const auto colours = HDRImageShader(image);
            constexpr auto Height = static_cast<Float>(0.1);
            const auto check = [&](const SceneObject& object)
            {
                auto bent = 0;
                for (auto index = 0; index < 60; ++index)
                {
                    const auto hit = hitFrom(object, around(index));
                    const auto normal =
                        BumpShader(std::make_unique<HDRImageShader>(image), Height).sample(object, hit);
                    assertAlike(normal, BumpShader(samplesOf(colours), Height).sample(object, hit), 0.05, L"samples");
                    assertAlike(
                        normal, BumpShader(std::make_unique<HDRImageChannelShader>(image, ImageChannel::Red), Height)
                        .sample(object, hit), 1e-3, L"a channel"
                    );
                    bent += dot3(normal, hit.smoothedNormal) < static_cast<Float>(0.9999) ? 1 : 0;
                }
                Assert::IsTrue(bent > 30, L"it bends", LINE_INFO());
            };
            SceneObject ball("ball");
            ball.setForm(std::make_unique<Sphere>());
            ball.scale(Two<Float3>());
            check(ball);
            SceneObject both("a ball within a larger one");
            TransformInfo larger;
            larger.scale = Two<Float3>();
            both.setForm(std::make_unique<CSGNode>(
                CSGOperation::Intersection, CSGOperand(std::make_unique<Sphere>()),
                CSGOperand(std::make_unique<Sphere>(), larger)
            ));
            check(both);
        }

        TEST_METHOD(lengthsAreTheScenesAndTurnWithTheObject)
        {
            // a sphere of the radius 2 as the unit sphere scaled: bumps as on one of that radius, turned along
            const auto bentAt = [](SceneObject& object, const Float4& towards)
            {
                auto material = ObjectShader::Material();
                material.normal = std::make_unique<BumpShader>(noise(Half<Float3>()), static_cast<Float>(0.1));
                object.setMaterial(std::move(material));
                auto hit = hitFrom(object, towards);
                object.bendNormal(hit, -towards);
                return hit.smoothedNormal;
            };
            const auto towards = direction(1, 2, 0.5);
            constexpr auto Turn = static_cast<Float>(35);
            SceneObject scaled("scaled");
            scaled.setForm(std::make_unique<Sphere>());
            scaled.scale(Two<Float3>());
            SceneObject turned("turned");
            turned.setForm(std::make_unique<Sphere>());
            turned.scale(Two<Float3>());
            turned.rotate(Float3(Zero<Float>(), Turn, Zero<Float>()));
            const auto normal = bentAt(scaled, towards);
            Assert::IsTrue(dot3(normal, towards) < static_cast<Float>(0.9999), L"it bends", LINE_INFO());

            // the same place of the turned one, seen by a turned ray
            const auto turn = rotate(Identity<MFloat4x4>(), Turn, OneY<Float4>());
            assertAlike(zeroW(turn * normal), bentAt(turned, zeroW(turn * towards)), 0.02, L"turned");
        }

        TEST_METHOD(aNegativeHeightTurnsHillsIntoHollows)
        {
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            const auto hit = hitFrom(object, direction(1, 2, 0.5));
            const auto along = [&](const double height)
            {
                const auto normal =
                    BumpShader(noise(One<Float3>()), static_cast<Float>(height)).sample(object, hit);
                return normal - hit.smoothedNormal * dot3v(normal, hit.smoothedNormal);
            };
            assertAlike(along(0.2), -along(-0.2), 1e-4, L"to the other side");
        }

        TEST_METHOD(whatIsFlatLeavesTheNormal)
        {
            SceneObject object("ball");
            object.setForm(std::make_unique<Sphere>());
            auto hit = hitFrom(object, direction(1, 2, 0.5));
            const auto even = BumpShader(heights([](const FacetIntersection&) { return One<Float>(); }), One<Float>());
            Assert::IsTrue(allTrue(even.sample(object, hit) == hit.smoothedNormal), L"one height", LINE_INFO());
            const auto fine = BumpShader(noise(Half<Float3>()), One<Float>());
            hit.width = static_cast<Float>(1.5);
            Assert::IsTrue(
                allTrue(fine.sample(object, hit) == hit.smoothedNormal), L"smaller than the ray", LINE_INFO()
            );
        }

        TEST_METHOD(tellsWhatItsHeightTakes)
        {
            const auto texels = waves();
            const auto& image = *texels;
            const auto ofImage = BumpShader(std::make_unique<HDRImageShader>(image), One<Float>());
            Assert::IsTrue(ofImage.samplesImage() && !ofImage.takesWidth(), L"an image", LINE_INFO());
            const auto ofNoise = BumpShader(noise(One<Float3>()), One<Float>());
            Assert::IsTrue(!ofNoise.samplesImage() && ofNoise.takesWidth(), L"a noise", LINE_INFO());
            const auto ofOther =
                BumpShader(heights([](const FacetIntersection&) { return One<Float>(); }), One<Float>());
            Assert::IsTrue(!ofOther.samplesImage() && ofOther.takesWidth(), L"its samples' step", LINE_INFO());
        }
    };
}
