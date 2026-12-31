#include "raytracing_tests.h"

#include "../common/TempFile.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/Plane.h"
#include "raytracing/geometry/forms/Sphere.h"
#include "raytracing/geometry/forms/csg/CSGNode.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/scene/Resources.h"
#include "raytracing/scene/Scene.h"
#include "raytracing/scene/SceneObject.h"

#include <array>
#include <cmath>
#include <fstream>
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
            // (of glass: a ray inside sees where it leaves it)
            object->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(One<Float4>()));
            object->scale(Half<Float3>());
            object->rotate(Float3(static_cast<Float>(20), static_cast<Float>(30), static_cast<Float>(40)));
            object->translate(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            return object;
        }

        // An object whose rays all go to its form's test: without the tests against its bounding and its plane
        class UnboundedObject final : public SceneObject
        {
        public:
            using SceneObject::SceneObject;

            void updateBounding() noexcept override
            {
                SceneObject::updateBounding();
                bounded = false;
                planar = false;
            }
        };

        template <typename Object>
        static std::unique_ptr<Object> placed(std::unique_ptr<const Form> form)
        {
            auto object = std::make_unique<Object>("object");
            object->setForm(std::move(form));
            object->scale(Float3(Half<Float>(), static_cast<Float>(0.75), static_cast<Float>(0.25)));
            object->rotate(Float3(static_cast<Float>(20), static_cast<Float>(30), static_cast<Float>(40)));
            object->translate(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            return object;
        }

        // Numbers from -1 to 1, the same in every run
        class Numbers
        {
        public:
            [[nodiscard]] Float next() noexcept
            {
                state = state * 1664525u + 1013904223u;
                return static_cast<Float>(state >> 8) / static_cast<Float>(1u << 23) - One<Float>();
            }

            [[nodiscard]] Float4 direction() noexcept
            {
                const auto x = next();
                const auto y = next();
                const auto z = next();
                return normalize3(Float4(x, y, z, Zero<Float>()) + Float4(static_cast<Float>(1e-3)) * OneX<Float4>());
            }

        private:
            UInt_32 state{12345u};
        };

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

        // In water rays cull front faces, to find where they leave it, but see the outside of a stone in there
        TEST_METHOD(aRayInWaterSeesTheOutsideOfWhatIsOpaque)
        {
            const auto start = Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3), One<Float>());
            for (const auto opaque : {false, true})
            {
                SceneObject ball{"ball"};
                ball.setForm(std::make_unique<Sphere>());
                ball.setTransmittanceShader(
                    std::make_unique<Resources::ConstMaterialShader>(opaque ? Zero<Float4>() : One<Float4>())
                );
                const auto ray = RayCast{
                    Ray{start, OneZ<Float4>()}, cullingOrientationToMask(One<Int>()), Zero<Size2>(), Unlimited
                };
                const auto expected = static_cast<Float>(opaque ? 2 : 4);
                auto hit = SceneIntersection();
                Assert::AreEqual(expected, ball.findNearestIntersection(ray, nullptr, hit), static_cast<Float>(1e-5),
                                 L"the nearest", LINE_INFO());
                Assert::AreEqual(opaque, z(hit.surfaceNormal) < Zero<Float>(), L"its side", LINE_INFO());
                Assert::AreEqual(expected, ball.findAnyIntersection(ray, nullptr, hit), static_cast<Float>(1e-5),
                                 L"any", LINE_INFO());
            }
        }

        // The tests a ray takes before the form's (against the object's box, a plane's sides, the plane it starts on)
        // change no hit: rays from around the object and from its surface, of every reach and culling, find what
        // they find without them, to the bit
        TEST_METHOD(testsBeforeTheFormChangeNoHit)
        {
            const auto center = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), One<Float>());
            for (const auto kind : {0, 1, 2})
            {
                const auto form = [kind]() -> std::unique_ptr<const Form>
                {
                    if (kind == 0)
                    {
                        return std::make_unique<Sphere>();
                    }
                    if (kind == 1)
                    {
                        return std::make_unique<Box>();
                    }
                    return std::make_unique<Plane>();
                };
                const auto object = placed<SceneObject>(form());
                const auto plain = placed<UnboundedObject>(form());
                auto numbers = Numbers();
                auto hits = 0;
                auto misses = 0;
                auto surfaceRays = 0;
                // whether the ray hits; the hits of the two objects
                const auto compare = [&](const RayCast& rayCast, const SceneIntersection* const origin,
                                         const RayCast& plainCast, const SceneIntersection* const plainOrigin,
                                         SceneIntersection& hit, SceneIntersection& plainHit)
                {
                    const auto distance = object->findNearestIntersection(rayCast, origin, hit);
                    const auto plainDistance = plain->findNearestIntersection(plainCast, plainOrigin, plainHit);
                    Assert::AreEqual(plainDistance, distance, L"the nearest hit", LINE_INFO());
                    if (distance < rayCast.maxDistance)
                    {
                        Assert::IsTrue(allTrue(hit.vertex == plainHit.vertex), L"its point", LINE_INFO());
                        Assert::IsTrue(allTrue(hit.surfaceNormal == plainHit.surfaceNormal), L"its normal", LINE_INFO());
                        ++hits;
                    }
                    else
                    {
                        ++misses;
                    }
                    auto any = SceneIntersection();
                    auto plainAny = SceneIntersection();
                    Assert::AreEqual(
                        plain->findAnyIntersection(plainCast, plainOrigin, plainAny),
                        object->findAnyIntersection(rayCast, origin, any), L"any hit", LINE_INFO()
                    );
                    return distance < rayCast.maxDistance;
                };
                for (auto i = 0; i < 4000; ++i)
                {
                    // from around the object, towards it or anywhere, with a reach of up to twice the distance
                    const auto offset = Float4(numbers.next(), numbers.next(), numbers.next(), Zero<Float>());
                    const auto origin = center + offset * Float4(static_cast<Float>(i % 4 == 0 ? 40 : 4));
                    const auto aim = center + Float4(numbers.next(), numbers.next(), numbers.next(), Zero<Float>());
                    const auto direction = i % 3 == 0 ? numbers.direction() : normalize3(zeroW(aim - origin));
                    const auto reach = i % 5 == 0
                                           ? Unlimited
                                           : (One<Float>() + numbers.next()) * length3(zeroW(center - origin));
                    const auto culling = cullingOrientationToMask(i % 3 - 1);
                    const auto rayCast = RayCast{Ray{origin, direction}, culling, Size2(0, 0), reach};
                    auto hit = SceneIntersection();
                    auto plainHit = SceneIntersection();
                    if (!compare(rayCast, nullptr, rayCast, nullptr, hit, plainHit))
                    {
                        continue;
                    }
                    // from the hit on, each object with its own origin ids
                    const auto onward = i % 2 == 0 ? numbers.direction() : direction;
                    const auto onwardReach =
                        i % 7 == 0 ? Unlimited : static_cast<Float>(3) * (One<Float>() + numbers.next());
                    const auto idsOf = [](const SceneObject& of, const SceneIntersection& at)
                    {
                        return Size2(reinterpret_cast<ASizeT>(&of), reinterpret_cast<ASizeT>(at.node));
                    };
                    auto next = SceneIntersection();
                    auto plainNext = SceneIntersection();
                    (void)compare(
                        RayCast{Ray{hit.vertex, onward}, culling, idsOf(*object, hit), onwardReach}, &hit,
                        RayCast{Ray{plainHit.vertex, onward}, culling, idsOf(*plain, plainHit), onwardReach}, &plainHit,
                        next, plainNext
                    );
                    ++surfaceRays;
                }
                const auto message = L"form " + std::to_wstring(kind);
                Assert::IsTrue(hits > 100, (message + L": rays that hit").c_str(), LINE_INFO());
                Assert::IsTrue(misses > 100, (message + L": rays that miss").c_str(), LINE_INFO());
                Assert::IsTrue(surfaceRays > 100, (message + L": rays from the surface").c_str(), LINE_INFO());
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

        // The hit's footprint is in the texture's coordinates, the mesh's maps in its own: the texture's transform must
        // not change how they are filtered
        TEST_METHOD(filtersTheNormalByTheFormsOwnTextureCoordinates)
        {
            TempFile file{".obj"};
            std::ofstream{file.path} << "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                                        "vn 0 0 1\nusemtl paint\nf 1/1/1 2/2/1 3/3/1 4/4/1\n";
            // two texels: tilted along u and along v
            auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
            mesh->setNormalMap(1, std::make_shared<const NormalMap>(
                2, 1, std::vector<unsigned char>{255, 128, 255, 255, 255, 255, 128, 255}, One<Float>()
            ));
            SceneObject object("painted");
            Assert::IsFalse(object.hasImageMaps(), L"no form", LINE_INFO());
            object.setForm(std::make_unique<Sphere>());
            Assert::IsFalse(object.hasImageMaps(), L"a sphere", LINE_INFO());
            object.setForm(std::move(mesh));
            Assert::IsTrue(object.hasImageMaps(), L"the mesh's map", LINE_INFO());

            const auto none = Zero<Float>();
            const auto hitOf = [&object]
            {
                auto hit = SceneIntersection();
                const RayCast rayCast{
                    Ray{Float4(static_cast<Float>(-0.25), static_cast<Float>(0.2), static_cast<Float>(5), One<Float>()),
                        -OneZ<Float4>()},
                    cullingOrientationToMask(-1), Size2(0, 0), Unlimited
                };
                Assert::IsTrue(
                    object.findNearestIntersection(rayCast, nullptr, hit) < Unlimited, L"a hit", LINE_INFO()
                );
                Assert::AreEqual(One<Float>(), hit.coverage, L"whole", LINE_INFO());
                return hit;
            };
            const auto assertMean = [](const SceneIntersection& hit)
            {
                const auto expected = Float4(std::sqrt(static_cast<Float>(1.0 / 6)))
                    * Float4(One<Float>(), One<Float>(), Two<Float>(), Zero<Float>());
                const auto off = vectorization::abs(zeroW(hit.smoothedNormal) - expected);
                Assert::IsTrue(allTrue(off < Float4(static_cast<Float>(0.005))), L"the map's mean", LINE_INFO());
            };

            auto hit = hitOf();
            const auto own = hit.smoothedNormal;
            hit.textureFootprint = Float4(Two<Float>(), none, none, none);
            Assert::IsTrue(object.filterNormal(hit), L"four texels wide, half of them taken", LINE_INFO());
            assertMean(hit);

            // the texture eight times along u, four times along v and turned: the same footprint is a part of a texel
            object.rotateTexture(static_cast<Float>(30));
            object.scaleTexture(Float2(static_cast<Float>(8), static_cast<Float>(4)));
            hit = hitOf();
            hit.textureFootprint = Float4(Two<Float>(), none, none, none);
            Assert::IsFalse(object.filterNormal(hit), L"within a texel of the mesh's map", LINE_INFO());
            Assert::IsTrue(allTrue(hit.smoothedNormal == own), L"the normal stays", LINE_INFO());
            hit.textureFootprint = Float4(static_cast<Float>(32), none, none, static_cast<Float>(32));
            Assert::IsTrue(object.filterNormal(hit), L"many texels", LINE_INFO());
            assertMean(hit);

            // the object turned by a quarter around the ray: the normal in the world turns along
            object.rotate(Float3(none, none, static_cast<Float>(90)));
            hit = hitOf();
            hit.textureFootprint = Float4(static_cast<Float>(32), none, none, static_cast<Float>(32));
            Assert::IsTrue(object.filterNormal(hit), L"many texels", LINE_INFO());
            const auto turned = hit.smoothedNormal * Float4(std::sqrt(static_cast<Float>(6)));
            Assert::AreEqual(NegativeOne<Float>(), x(turned) * y(turned), static_cast<Float>(0.02), L"x or y turned",
                             LINE_INFO());
            Assert::AreEqual(Two<Float>(), z(turned), static_cast<Float>(0.02), L"z as it was", LINE_INFO());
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
