#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/LayeredShader.h>

namespace raytracer::test
{
    TEST_CLASS(LayeredShaderTest)
    {
        static constexpr auto Tolerance = static_cast<Float>(1e-5);

        [[nodiscard]] static std::unique_ptr<const ObjectShader::MaterialShader> grey(const double value)
        {
            return std::make_unique<Resources::ConstMaterialShader>(Float4(static_cast<Float>(value)));
        }

        [[nodiscard]] static LayerPlace above(const double height, const double blend = 0.0)
        {
            auto place = LayerPlace();
            place.setHeights(
                static_cast<Float>(height), std::numeric_limits<Float>::infinity(), static_cast<Float>(blend)
            );
            return place;
        }

        [[nodiscard]] static Float sampleAt(const LayeredShader& shader, const double height)
        {
            const SceneObject object("test");
            FacetIntersection hit;
            hit.vertex = Float4(Zero<Float>(), static_cast<Float>(height), Zero<Float>(), One<Float>());
            hit.smoothedNormal = OneY<Float4>();
            return x(shader.sample(object, hit));
        }

        // Counts how often it is asked
        struct CountingShader final : ObjectShader::MaterialShader
        {
            int* count;

            explicit CountingShader(int& countIn) noexcept : count(&countIn)
            {
            }

            [[nodiscard]] Float4 sample(const ObjectShader&, const FacetIntersection&) const noexcept override
            {
                ++*count;
                return One<Float4>();
            }

            [[nodiscard]] bool samplesImage() const noexcept override
            {
                return true;
            }

            [[nodiscard]] bool takesWidth() const noexcept override
            {
                return true;
            }
        };

    public:
        TEST_METHOD(layersCoverWhatLiesBelow)
        {
            std::vector<LayeredShader::Layer> layers;
            layers.push_back({grey(0.4), above(10.0, 2.0)});
            layers.push_back({grey(0.8), above(20.0)});
            const auto shader = LayeredShader(grey(0.1), std::move(layers));
            Assert::AreEqual(static_cast<Float>(0.1), sampleAt(shader, 0.0), Tolerance, L"the ground", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), sampleAt(shader, 10.0), Tolerance, L"in between", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), sampleAt(shader, 15.0), Tolerance, L"the first", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.8), sampleAt(shader, 25.0), Tolerance, L"the second", LINE_INFO());
        }

        TEST_METHOD(whatIsCoveredIsntSampled)
        {
            auto count = 0;
            std::vector<LayeredShader::Layer> layers;
            layers.push_back({grey(0.4), above(10.0)});
            const auto shader = LayeredShader(std::make_unique<CountingShader>(count), std::move(layers));
            Assert::AreEqual(static_cast<Float>(0.4), sampleAt(shader, 15.0), Tolerance, L"covered", LINE_INFO());
            Assert::AreEqual(0, count, L"not asked", LINE_INFO());
            Assert::AreEqual(One<Float>(), sampleAt(shader, 5.0), Tolerance, L"bare", LINE_INFO());
            Assert::AreEqual(1, count, L"asked", LINE_INFO());
        }

        TEST_METHOD(tellsWhatItsChannelsTake)
        {
            const auto plain = LayeredShader(grey(0.1), {});
            Assert::IsFalse(plain.samplesImage(), L"no image", LINE_INFO());
            Assert::IsFalse(plain.takesWidth(), L"no width", LINE_INFO());

            auto count = 0;
            std::vector<LayeredShader::Layer> layers;
            layers.push_back({std::make_unique<CountingShader>(count), above(1.0)});
            const auto image = LayeredShader(grey(0.1), std::move(layers));
            Assert::IsTrue(image.samplesImage(), L"a layer's image", LINE_INFO());
            Assert::IsTrue(image.takesWidth(), L"a layer's width", LINE_INFO());

            auto patches = LayerPlace();
            patches.setPatches(Half<Float>(), One<Float>(), Zero<Float>(), 1u);
            std::vector<LayeredShader::Layer> patched;
            patched.push_back({grey(0.5), patches});
            const auto withPatches = LayeredShader(grey(0.1), std::move(patched));
            Assert::IsFalse(withPatches.samplesImage(), L"noise is no image", LINE_INFO());
            Assert::IsTrue(withPatches.takesWidth(), L"the patches' width", LINE_INFO());
        }
    };
}
