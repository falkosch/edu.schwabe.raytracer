#include "raytracing_tests.h"

#include "../geometry/forms/meshes/cut_cube.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/scene/object_glows.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/shaders/BoxFacesShader.h>

#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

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

        // One whose form names materials: its own is dark, the others glow as told
        static std::unique_ptr<SceneObject>
        glowingParts(std::unique_ptr<const Form> form, const std::initializer_list<Float4> emittances)
        {
            auto object = glowingParts(form.get(), emittances);
            object->setForm(std::move(form));
            return object;
        }

        static std::unique_ptr<SceneObject>
        glowingParts(const Form* const borrowed, const std::initializer_list<Float4> emittances)
        {
            auto object = glowing(nullptr, Zero<Float4>());
            object->setForm(borrowed);
            std::vector<ObjectShader::Material> materials;
            for (const auto& emittance : emittances)
            {
                const auto none = [] { return std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()); };
                ObjectShader::Material material;
                material.diffusion = none();
                material.reflectance = none();
                material.specular = none();
                material.roughness = std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>()));
                material.transmittance = none();
                material.refractionEta = std::make_unique<Resources::ConstMaterialShader>(One<Float4>());
                material.emittance = std::make_unique<Resources::ConstMaterialShader>(emittance);
                materials.push_back(std::move(material));
            }
            object->setOperandMaterials(std::move(materials));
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

        // The facets that name a glowing material are a light of their own, seen from the outside of the closed mesh
        // they are part of alone: a cube's four whole sides, or what a cutout left of its two others
        TEST_METHOD(theGlowingPartOfAMeshIsAFormLight)
        {
            const auto green = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto mesh = cutCube(true);
            const auto sides = glowingParts(mesh.get(), {Zero<Float4>(), green});
            const auto glows = objectGlows(*sides, {});
            Assert::AreEqual(One<ASizeT>(), glows.size(), L"one", LINE_INFO());
            Assert::IsTrue(allTrue(zeroW(glows[0]->emittance.rgb()) == green), L"its colour", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(4), glows[0]->form->emittingArea, static_cast<Float>(1e-4), L"four sides",
                LINE_INFO()
            );
            const auto whole = glowingParts(mesh.get(), {green, green});
            const auto both = objectGlows(*whole, {});
            Assert::AreEqual(Two<ASizeT>(), both.size(), L"two", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), both[0]->form->emittingArea, static_cast<Float>(0.02), L"two halves", LINE_INFO()
            );
        }

        // A sphere's crater
        TEST_METHOD(theGlowingOperandOfACSGFormIsAFormLight)
        {
            const auto lava = Float4(static_cast<Float>(5), One<Float>(), Zero<Float>(), Zero<Float>());
            auto crater = CSGOperand(std::make_unique<Sphere>(OneZ<Float4>() + OneW<Float4>(), Half<Float>()));
            crater.setMaterial(One<UInt_32>());
            const auto ball = glowingParts(
                std::make_unique<CSGNode>(
                    CSGOperation::Difference, CSGOperand(std::make_unique<Sphere>()), std::move(crater)
                ),
                {lava}
            );
            FormParts parts;
            const auto glows = objectGlows(*ball, {}, {}, parts);
            Assert::AreEqual(One<ASizeT>(), glows.size(), L"one", LINE_INFO());
            // what leaves a hollow is what its opening would send: where a sphere of radius r around a point of the
            // unit sphere cuts that one, a disc of the radius r sqrt(1 - r^2 / 4)
            const auto square = static_cast<Float>(0.25);
            Assert::AreEqual(
                Pi<Float>() * square * (One<Float>() - square * static_cast<Float>(0.25)), glows[0]->form->emittingArea,
                static_cast<Float>(0.02), L"the crater's opening", LINE_INFO()
            );
            Assert::AreEqual(One<ASizeT>(), parts.size(), L"kept for the next", LINE_INFO());

            // the same part again, not built anew
            const auto again = objectGlows(*ball, {}, glows, parts);
            Assert::IsTrue(again[0]->form->form == glows[0]->form->form, L"the same part", LINE_INFO());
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
