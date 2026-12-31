#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Form.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/ViewMedium.h>

#include <memory>

namespace raytracer::test
{
    TEST_CLASS(ViewMediumTest)
    {
        // A form of the size at a place that absorbs what goes through it within the length; none lets nothing through
        static const SceneObject* add(
            Scene& scene, std::unique_ptr<Form> form, const Float3& center, const Float size, const Float length
        )
        {
            auto object = std::make_unique<SceneObject>("object");
            object->setForm(std::move(form));
            object->scale(Float3(size));
            object->translate(center);
            object->setTransmittanceShader(
                std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(length)))
            );
            const auto* const added = object.get();
            scene.getSceneObjects().push_back(std::move(object));
            return added;
        }

        static const ObjectShader* mediumAt(const Scene& scene, const double x, const double y, const double z)
        {
            return ViewMedium::around(
                scene, Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>())
            ).getObject();
        }

    public:
        TEST_METHOD(theInnermostFilledObjectIsAroundThePoint)
        {
            Scene scene{};
            const auto* const water = add(scene, std::make_unique<Box>(), Zero<Float3>(), Two<Float>(), One<Float>());
            const auto* const ball = add(scene, std::make_unique<Sphere>(), Zero<Float3>(), One<Float>(), One<Float>());
            // (a wall that the point lies in, and a pane without an inside over it)
            add(scene, std::make_unique<Box>(), Zero<Float3>(), Half<Float>(), Zero<Float>());
            add(scene, std::make_unique<Disc>(), Float3(Zero<Float>(), static_cast<Float>(0.1), Zero<Float>()),
                One<Float>(), One<Float>());
            scene.buildSceneGraph();

            Assert::IsTrue(mediumAt(scene, 0, 0, 0) == ball, L"in the ball in the water", LINE_INFO());
            Assert::IsTrue(mediumAt(scene, 1.5, 0, 0) == water, L"in the water", LINE_INFO());
            Assert::IsTrue(mediumAt(scene, 0, -1.5, 0) == water, L"in the water under the ball", LINE_INFO());
            Assert::IsTrue(mediumAt(scene, 0, -3, 0) == nullptr, L"under all of it", LINE_INFO());
            Assert::IsTrue(mediumAt(scene, 3, 0, 0) == nullptr, L"beside it", LINE_INFO());
        }

        // Its rays see the far sides of what it is in, and what they show is dimmed by the way
        TEST_METHOD(itAbsorbsAndShowsItsFarSides)
        {
            Scene scene{};
            add(scene, std::make_unique<Box>(), Zero<Float3>(), One<Float>(), Two<Float>());
            scene.buildSceneGraph();
            const auto context = scene.createSpectralContext(static_cast<Float>(450));
            const auto inside = ViewMedium::around(scene, OneW<Float4>());
            const auto air = ViewMedium();

            RayCast rayCast;
            rayCast.cullingMask = inside.cullingMask(NegativeOne<Int>());
            Assert::IsTrue(frontfaceCulled(rayCast), L"inside", LINE_INFO());
            rayCast.cullingMask = air.cullingMask(NegativeOne<Int>());
            Assert::IsFalse(frontfaceCulled(rayCast), L"in air", LINE_INFO());

            Assert::IsTrue(allTrue(air.passing(One<Float>(), context) == One<Float8>()), L"clear air", LINE_INFO());
            const auto passing = inside.passing(One<Float>(), context);
            Assert::AreEqual(
                static_cast<Float>(0.6065), horizontalSum(passing) / static_cast<Float>(8), static_cast<Float>(0.01),
                L"half of its absorption length", LINE_INFO()
            );
        }
    };
}
