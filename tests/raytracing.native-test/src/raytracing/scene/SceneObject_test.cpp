#include "raytracing_tests.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/Sphere.h"
#include "raytracing/geometry/forms/csg/CSGNode.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/scene/Resources.h"
#include "raytracing/scene/Scene.h"
#include "raytracing/scene/SceneObject.h"

#include <array>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(SceneObjectTest)
    {
        static constexpr Float Unlimited = std::numeric_limits<Float>::max();

        // A cube from -1 to 1 with a slab beside it from x = 2 to 3
        static std::unique_ptr<Mesh> cubeAndSlab()
        {
            const std::vector square{
                NegativeOne<Float2>(), Float2(One<Float>(), NegativeOne<Float>()), One<Float2>(),
                Float2(NegativeOne<Float>(), One<Float>())
            };
            const std::vector<std::array<Float4, 8>> slabs{{
                Float4(Two<Float>(), NegativeOne<Float>(), NegativeOne<Float>(), One<Float>()),
                Float4(Two<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()),
                Float4(Two<Float>(), One<Float>(), One<Float>(), One<Float>()),
                Float4(Two<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()),
                Float4(static_cast<Float>(3), NegativeOne<Float>(), NegativeOne<Float>(), One<Float>()),
                Float4(static_cast<Float>(3), One<Float>(), NegativeOne<Float>(), One<Float>()),
                Float4(static_cast<Float>(3), One<Float>(), One<Float>(), One<Float>()),
                Float4(static_cast<Float>(3), NegativeOne<Float>(), One<Float>(), One<Float>()),
            }};
            return Mesh::buildLoftMesh(
                square, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<BruteForceSAHKDTreeBalancer>(), nullptr, slabs
            );
        }

        static std::unique_ptr<SceneObject> objectOf(std::unique_ptr<const Form> form)
        {
            auto object = std::make_unique<SceneObject>("object");
            object->setForm(std::move(form));
            object->scale(Half<Float3>());
            object->rotate(Float3(static_cast<Float>(20), static_cast<Float>(30), static_cast<Float>(40)));
            object->translate(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            return object;
        }

        static RayCast rayFrom(
            const SceneIntersection& origin, const ObjectGeometry& object, const Float4& direction,
            const Int cullingOrientation, const Float maxDistance
        )
        {
            return RayCast{
                Ray{origin.vertex, direction}, cullingOrientationToMask(cullingOrientation),
                Size2(reinterpret_cast<ASizeT>(&object), reinterpret_cast<ASizeT>(origin.node)), maxDistance
            };
        }

        // The hit of a ray from outside towards the object's middle, from the side its +x axis points to
        static SceneIntersection hitFromOutside(const SceneObject& object, const Float4& middle, const Float4& axis)
        {
            auto hit = SceneIntersection();
            const auto direction = normalize3(
                -axis
                + Float4(static_cast<Float>(0.02), static_cast<Float>(0.03), static_cast<Float>(-0.01), Zero<Float>())
            );
            const RayCast rayCast{
                Ray{oneW(middle - direction * Float4(static_cast<Float>(10))), direction}, cullingOrientationToMask(-1),
                Size2(0, 0), Unlimited
            };
            Assert::IsTrue(object.findNearestIntersection(rayCast, nullptr, hit) < Unlimited, L"a hit", LINE_INFO());
            hit.object = &object;
            return hit;
        }

        // The world-space direction of the model's +x axis, by the normal of a box's face
        static Float4 modelAxisX()
        {
            const auto box = objectOf(std::make_unique<Box>());
            for (const auto& direction : {OneX<Float4>(), -OneX<Float4>(), OneY<Float4>(), -OneY<Float4>(),
                                          OneZ<Float4>(), -OneZ<Float4>()})
            {
                auto hit = SceneIntersection();
                const RayCast rayCast{
                    Ray{oneW(
                            Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>())
                            - direction * Float4(static_cast<Float>(10))
                        ),
                        direction},
                    cullingOrientationToMask(-1), Size2(0, 0), Unlimited
                };
                Assert::IsTrue(
                    box->findNearestIntersection(rayCast, nullptr, hit) < Unlimited, L"a ray on each face", LINE_INFO()
                );
                if (x(hit.msSurfaceNormal) > Half<Float>())
                {
                    return hit.surfaceNormal;
                }
            }
            Assert::Fail(L"no ray hits the +x face", LINE_INFO());
        }

        // For each reach, the distance of the nearest hit on the object: the same wherever the reach is long enough.
        // Any hit is that one or one behind it.
        static void assertHitAt(
            const SceneObject& object, const SceneIntersection& origin, const Float4& direction,
            const Int cullingOrientation, const Float expected
        )
        {
            for (const auto reach : std::initializer_list<Float>{
                     Unlimited, static_cast<Float>(1e6), static_cast<Float>(100), static_cast<Float>(5),
                     static_cast<Float>(1.2)
                 })
            {
                const auto rayCast = rayFrom(origin, object, direction, cullingOrientation, reach);
                const auto distance = expected < reach ? expected : reach;
                const auto message = L"reach " + std::to_wstring(reach);
                auto nearest = SceneIntersection();
                Assert::AreEqual(
                    distance, object.findNearestIntersection(rayCast, &origin, nearest),
                    distance * static_cast<Float>(1e-4), message.c_str(), LINE_INFO()
                );
                auto any = SceneIntersection();
                const auto anyDistance = object.findAnyIntersection(rayCast, &origin, any);
                Assert::AreEqual(expected < reach, anyDistance < reach, message.c_str(), LINE_INFO());
                Assert::IsTrue(anyDistance >= distance * static_cast<Float>(0.9999), message.c_str(), LINE_INFO());
            }
        }

    public:
        // A ray that faces into the surface it starts on (a reflection about a smoothed normal) passes it and finds the
        // rest of its object
        TEST_METHOD(rayIntoAMeshFindsItsFarSideAtAnyReach)
        {
            const auto axis = modelAxisX();
            const auto object = objectOf(cubeAndSlab());
            // from the slab's face at x = 3 to the cube's at x = 1, half the size in world space
            const auto slab =
                hitFromOutside(*object, Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), One<Float>()), axis);
            Assert::AreEqual(
                static_cast<Float>(3), x(slab.msVertex), static_cast<Float>(1e-5), L"starts on the slab", LINE_INFO()
            );
            assertHitAt(*object, slab, -axis, -1, One<Float>());
            // along the normal, nothing
            assertHitAt(*object, slab, axis, -1, Unlimited);
            // from inside, front faces culled: out through the far side of the slab
            assertHitAt(*object, slab, -axis, 1, Half<Float>());
        }

        TEST_METHOD(rayFromAConvexFormFindsItsFarSideOnlyAtAnyReach)
        {
            const auto axis = modelAxisX();
            for (const auto sphere : {false, true})
            {
                const auto object = objectOf(
                    sphere ? std::unique_ptr<const Form>(std::make_unique<Sphere>())
                           : std::unique_ptr<const Form>(std::make_unique<Box>())
                );
                const auto front = hitFromOutside(
                    *object, Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), One<Float>()), axis
                );
                const auto into = -front.surfaceNormal;
                assertHitAt(*object, front, into, -1, Unlimited);
                assertHitAt(*object, front, -into, -1, Unlimited);
                // seen from inside, front faces culled: the far side, outwards nothing
                assertHitAt(*object, front, into, 1, One<Float>());
                assertHitAt(*object, front, -into, 1, Unlimited);
                // without culling: the far side, outwards nothing
                assertHitAt(*object, front, into, 0, One<Float>());
                assertHitAt(*object, front, -into, 0, Unlimited);
            }
        }

        // Where a ray starts, only the object there leaves out the facet, not another one of the same mesh
        TEST_METHOD(anotherObjectOfTheMeshKeepsTheOriginsFacet)
        {
            const auto mesh = cubeAndSlab();
            SceneObject left{"left"}, right{"right"};
            left.setForm(mesh.get());
            right.setForm(mesh.get());
            // turned about y, its slab's face at x = 3 faces the left one's
            right.rotate(Float3(Zero<Float>(), static_cast<Float>(180), Zero<Float>()));
            right.translate(Float3(static_cast<Float>(10), Zero<Float>(), Zero<Float>()));

            auto origin = SceneIntersection();
            const RayCast toLeft{
                Ray{Float4(static_cast<Float>(5), Half<Float>(), static_cast<Float>(0.01), One<Float>()),
                    -OneX<Float4>()},
                cullingOrientationToMask(-1), Size2(0, 0), Unlimited
            };
            Assert::AreEqual(
                Two<Float>(), left.findNearestIntersection(toLeft, nullptr, origin), static_cast<Float>(1e-5), L"left",
                LINE_INFO()
            );
            const auto toRight = rayFrom(origin, left, OneX<Float4>(), -1, Unlimited);
            auto hit = SceneIntersection();
            Assert::AreEqual(
                static_cast<Float>(4), right.findNearestIntersection(toRight, &origin, hit), static_cast<Float>(1e-5),
                L"right", LINE_INFO()
            );
            Assert::IsTrue(hit.node == origin.node, L"by the same facet", LINE_INFO());
            // any hit may be the cube's behind the slab
            Assert::IsTrue(
                right.findAnyIntersection(toRight, &origin, hit) <= static_cast<Float>(6.00001), L"any", LINE_INFO()
            );
        }

        // What a ray finds in the scene doesn't depend on which object is tested first
        TEST_METHOD(shadesEachHitByTheMaterialOfItsOperand)
        {
            // a unit sphere without one of radius 0.5 around (0, 0, 1), its crater in the first operand material
            CSGOperand crater(std::make_unique<Sphere>(OneZ<Float4>() + OneW<Float4>(), Half<Float>()));
            crater.setMaterial(One<UInt_32>());
            SceneObject deathStar("death star");
            deathStar.setForm(std::make_unique<CSGNode>(
                CSGOperation::Difference, CSGOperand(std::make_unique<Sphere>()), std::move(crater)
            ));
            deathStar.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(One<Float4>()));
            std::vector<ObjectShader::Material> materials(1);
            materials.front().diffusion = std::make_unique<Resources::ConstMaterialShader>(Half<Float4>());
            deathStar.setOperandMaterials(std::move(materials));
            SceneObject sphere("sphere");
            sphere.setForm(std::make_unique<Sphere>());
            sphere.translate(Float3(static_cast<Float>(3), Zero<Float>(), Zero<Float>()));

            const auto rayFromFront = [](const Float4& origin)
            {
                return RayCast{Ray{origin, -OneZ<Float4>()}, cullingOrientationToMask(-1), Size2(0, 0), Unlimited};
            };
            auto hit = SceneIntersection();
            Assert::IsTrue(deathStar.findNearestIntersection(
                               rayFromFront(Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(3), One<Float>())),
                               nullptr, hit) < Unlimited, L"the crater", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), hit.material, L"the crater's material", LINE_INFO());
            Assert::IsTrue(allTrue(deathStar.sampleDiffusion(hit) == Half<Float4>()), L"its diffusion", LINE_INFO());
            hit.material = Zero<UInt_32>();
            Assert::IsTrue(allTrue(deathStar.sampleDiffusion(hit) == One<Float4>()), L"the object's", LINE_INFO());
            hit.material = Two<UInt_32>();
            Assert::IsTrue(allTrue(deathStar.sampleDiffusion(hit) == One<Float4>()), L"the object's beyond its own",
                           LINE_INFO());

            // the same record on another object's form, which names no material
            hit.material = One<UInt_32>();
            Assert::IsTrue(sphere.findNearestIntersection(
                               rayFromFront(Float4(static_cast<Float>(3), Zero<Float>(), static_cast<Float>(3),
                                                   One<Float>())),
                               nullptr, hit) < Unlimited, L"the sphere", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), hit.material, L"the sphere's own", LINE_INFO());
        }

        TEST_METHOD(testingOrderDoesNotChangeTheHit)
        {
            const auto axis = modelAxisX();
            for (const auto meshFirst : {false, true})
            {
                // no tree: the objects are tested in their order
                Scene scene{nullptr, nullptr};
                auto mesh = objectOf(cubeAndSlab());
                auto behind = std::make_unique<SceneObject>("behind");
                behind->setForm(std::make_unique<Sphere>());
                behind->scale(Half<Float3>());
                const auto position = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>())
                                      - axis * Float4(static_cast<Float>(4));
                behind->translate(Float3(x(position), y(position), z(position)));
                const auto* const meshObject = mesh.get();
                scene.getSceneObjects().push_back(meshFirst ? std::move(mesh) : std::move(behind));
                scene.getSceneObjects().push_back(meshFirst ? std::move(behind) : std::move(mesh));
                scene.buildSceneGraph();

                const auto slab = hitFromOutside(
                    *meshObject, Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), One<Float>()), axis
                );
                const auto rayCast = rayFrom(slab, *meshObject, -axis, -1, Unlimited);
                auto hit = slab;
                Assert::AreEqual(
                    One<Float>(), scene.findNearestIntersection(rayCast, &slab, hit), static_cast<Float>(1e-4),
                    L"the cube", LINE_INFO()
                );
                Assert::IsTrue(hit.object == meshObject, L"of the mesh", LINE_INFO());
            }
        }
    };
}
