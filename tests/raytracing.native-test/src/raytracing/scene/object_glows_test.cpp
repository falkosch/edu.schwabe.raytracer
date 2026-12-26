#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/scene/object_glows.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/shaders/BoxFacesShader.h>

#include <memory>
#include <utility>

namespace raytracer::test
{
    TEST_CLASS(ObjectGlowsTest)
    {
        static std::unique_ptr<SceneObject> glowing(std::unique_ptr<const Form> form, const Float4& emittance)
        {
            auto object = std::make_unique<SceneObject>("glowing");
            object->setForm(std::move(form));
            object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(emittance));
            return object;
        }

    public:
        TEST_METHOD(aGlowingObjectIsAFormLight)
        {
            const auto orange = Float4(static_cast<Float>(3), One<Float>(), Half<Float>(), Zero<Float>());
            auto ball = glowing(std::make_unique<Sphere>(), orange);
            ball->scale(Two<Float3>());
            ball->translate(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            const auto glows = objectGlows(*ball, {});
            Assert::AreEqual(One<ASizeT>(), glows.size(), L"one", LINE_INFO());
            const auto& glow = *glows.front();
            Assert::IsTrue(static_cast<bool>(glow.form), L"a form light", LINE_INFO());
            Assert::IsTrue(allTrue(zeroW(glow.emittance.rgb()) == orange), L"its radiance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), z(glow.position), L"its place", LINE_INFO());

            // moved, it keeps its form light; larger, it has another
            ball->translate(OneX<Float3>());
            const auto moved = objectGlows(*ball, {}, glows);
            Assert::IsTrue(moved.front()->form->emittingArea == glow.form->emittingArea, L"the same", LINE_INFO());
            Assert::AreEqual(Two<Float>(), x(moved.front()->position), L"moved", LINE_INFO());
            ball->scale(Two<Float3>());
            Assert::IsTrue(
                objectGlows(*ball, {}, moved).front()->form->emittingArea
                    > static_cast<Float>(3.9) * glow.form->emittingArea,
                L"another", LINE_INFO()
            );
        }

        TEST_METHOD(aDiscGlowsFromBothSides)
        {
            const auto disc = glowing(std::make_unique<Disc>(), zeroW(One<Float4>()));
            const auto glows = objectGlows(*disc, {});
            Assert::AreEqual(Two<ASizeT>(), glows.size(), L"two", LINE_INFO());
            Assert::IsTrue(
                allTrue(glows[0]->form->model * OneY<Float4>() == -(glows[1]->form->model * OneY<Float4>())),
                L"one turned around", LINE_INFO()
            );
        }

        // Dark objects, a light's own, and a plane, which is no light's shape
        TEST_METHOD(othersHaveNone)
        {
            const auto dark = glowing(std::make_unique<Sphere>(), Zero<Float4>());
            Assert::IsTrue(objectGlows(*dark, {}).empty(), L"dark", LINE_INFO());
            const auto plane = glowing(std::make_unique<Plane>(), zeroW(One<Float4>()));
            Assert::IsTrue(objectGlows(*plane, {}).empty(), L"a plane", LINE_INFO());
            auto emitter = glowing(std::make_unique<Sphere>(), zeroW(One<Float4>()));
            LightInfo light;
            emitter->setLightEmitter(&light);
            Assert::IsTrue(objectGlows(*emitter, {}).empty(), L"a light's", LINE_INFO());
        }

        // A box that glows on one of its faces: what all around see of it on the mean, a sixth
        TEST_METHOD(aVaryingEmittanceCountsByItsMean)
        {
            auto box = glowing(std::make_unique<Box>(), Zero<Float4>());
            box->setEmittanceShader(
                std::make_unique<BoxFacesShader<ObjectShader, FacetIntersection, Float4>>(
                    LightInfo::faceBit(1, false), zeroW(Float4(static_cast<Float>(6))), Zero<Float4>()
                )
            );
            const auto glows = objectGlows(*box, {});
            Assert::AreEqual(One<ASizeT>(), glows.size(), L"one", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), x(glows.front()->emittance.rgb()), static_cast<Float>(0.15), L"a sixth", LINE_INFO()
            );
        }
    };
}
