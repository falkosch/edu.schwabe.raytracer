#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/caustics/CausticCaster.h>

#include <shading.h>

#include <memory>

namespace raytracer::test
{
    using namespace shading;

    TEST_CLASS(CausticCasterTest)
    {
        // A sphere stretched to the half extents (1, 2, 3) around (1, 0, 0)
        [[nodiscard]] static std::unique_ptr<SceneObject> object()
        {
            auto object = std::make_unique<SceneObject>("caster");
            object->setForm(std::make_unique<Sphere>());
            object->scale(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            object->translate(Float3(One<Float>(), Zero<Float>(), Zero<Float>()));
            return object;
        }

        [[nodiscard]] static LightInfo lightAt(const Float4& position)
        {
            LightInfo light{};
            light.position = position;
            return light;
        }

    public:
        TEST_METHOD(itsPointsCoverTheBoxByTheirDensity)
        {
            const auto caster = object();
            const auto box = CausticCaster(*caster);
            const auto light =
                lightAt(Float4(static_cast<Float>(4), static_cast<Float>(5), Zero<Float>(), One<Float>()));
            constexpr auto Count = ASizeT{4096};
            auto area = 0.0;
            auto towardsLight = Zero<ASizeT>();
            for (auto i = Zero<ASizeT>(); i < Count; ++i)
            {
                const auto xi = sequencePoint2D(Zero<UInt_32>(), i);
                const auto point = box.pointTowards(light, x(xi), y(xi));
                Assert::IsTrue(point.density > Zero<Float>(), L"a point", LINE_INFO());
                area += 1.0 / static_cast<double>(point.density);
                const auto fromMiddle = point.position - (OneX<Float4>() + OneW<Float4>());
                Assert::IsTrue(dot3(fromMiddle, point.normal) > Zero<Float>(), L"an outer normal", LINE_INFO());
                // on a face: as far out as the box along its normal
                const auto half = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
                Assert::AreEqual(
                    dot3(half, abs(point.normal)), dot3(fromMiddle, point.normal), static_cast<Float>(0.01),
                    L"on a face", LINE_INFO()
                );
                towardsLight += dot3(point.normal, light.position - point.position) > Zero<Float>();
            }
            // the box of 2 x 4 x 6: the mean of 1 / density is its area
            Assert::AreEqual(88.0, area / static_cast<double>(Count), 2.0, L"its area", LINE_INFO());
            Assert::IsTrue(towardsLight > Count * 3 / 4, L"most of them towards the light", LINE_INFO());
        }

        TEST_METHOD(itContainsWhatLiesInItsBox)
        {
            const auto caster = object();
            const auto box = CausticCaster(*caster);
            const auto at = [](const double x, const double y, const double z)
            {
                return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
            };
            Assert::IsTrue(box.contains(at(1.9, 1.9, -2.9)), L"in a corner", LINE_INFO());
            Assert::IsFalse(box.contains(at(-0.1, 0.0, 0.0)), L"beside it", LINE_INFO());
            Assert::IsFalse(box.contains(at(1.0, 0.0, 3.1)), L"behind it", LINE_INFO());
        }

        TEST_METHOD(aFlatFormHasTwoSides)
        {
            auto flat = std::make_unique<SceneObject>("flat");
            flat->setForm(std::make_unique<Box>());
            flat->scale(Float3(One<Float>(), static_cast<Float>(1e-6), One<Float>()));
            const auto box = CausticCaster(*flat);
            const auto light = lightAt(Float4(Zero<Float>(), static_cast<Float>(10), Zero<Float>(), One<Float>()));
            const auto point = box.pointTowards(light, Half<Float>() * Half<Float>(), Half<Float>());
            Assert::IsTrue(point.density > static_cast<Float>(0.2), L"most of its points", LINE_INFO());
        }
    };
}
