#include "scenemodel_tests.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

#include <raytracing/common/float_array.h>

#include <raytracing/geometry/forms/WavyForm.h>
#include <raytracing/shading/PortalView.h>
#include <raytracing/shading/fog/Fog.h>
#include <raytracing/shading/heat/HeatPlumes.h>
#include <raytracing/shading/heat/SkyCourse.h>
#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>
#include <raytracing/shading/shaders/SpaceShader.h>
#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
#include <raytracing/shading/spectral/metal_ior.h>

#include <scenemodel/orientation_of.h>
#include <scenemodel/plants_compilation.h>

namespace scenemodel::test
{
    namespace
    {
        SceneModel litScene()
        {
            SceneModel scene;
            scene.name = "lit";
            LightModel key;
            key.name = "key";
            key.type = LightType::Point;
            key.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            scene.lights.push_back(key);
            LightModel sphere;
            sphere.name = "sphere light";
            sphere.type = LightType::Sphere;
            sphere.position = One<Float3>();
            sphere.radius = static_cast<Float>(0.1);
            scene.lights.push_back(sphere);
            LightModel box;
            box.name = "softbox";
            box.type = LightType::Box;
            box.position = Float3(NegativeOne<Float>(), One<Float>(), Zero<Float>());
            box.size = Float3(One<Float>(), static_cast<Float>(0.02), Half<Float>());
            box.emittingFaces = LightModel::faceBit(1, false);
            scene.lights.push_back(box);

            ObjectModel floor;
            floor.name = "floor";
            floor.form.kind = FormKind::Plane;
            floor.placement.rotation = Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>());
            scene.objects.push_back(floor);
            ObjectModel ball;
            ball.name = "ball";
            ball.form.kind = FormKind::Sphere;
            ball.placement.scale = Half<Float3>();
            ball.placement.translation = Float3(Zero<Float>(), NegativeOne<Float>(), Zero<Float>());
            ball.placement.anchor = Anchor::Bottom;
            scene.objects.push_back(ball);
            return scene;
        }

        // A spot 2 above the origin aimed down at it: the default luminaire (an emitter disc of radius 0.02 0.2 behind
        // a shutter disc of radius 0.1), or of the shapes
        LightModel spotLight(
            const SpotOutlineShape emitter = SpotOutlineShape::Disc, const SpotOutlineShape shutter = SpotOutlineShape::Disc,
            const bool housing = false
        )
        {
            LightModel spot;
            spot.name = "spot";
            spot.type = LightType::Spot;
            spot.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            spot.target = Zero<Float3>();
            spot.spot.emitter.shape = emitter;
            spot.spot.shutter.shape = shutter;
            spot.spot.housing = housing;
            return spot;
        }

        // Where a ray from the point in the direction meets the object (the ray's reach 100 where it misses)
        Float hitDistance(
            const raytracer::SceneObject& object, const Float4& point, const Float4& direction,
            raytracer::FacetIntersection& hit
        )
        {
            return object.findNearestIntersection(
                primitives::RayCast{
                    primitives::Ray{point, direction}, primitives::cullingOrientationToMask(-1), Size2(0, 0),
                    static_cast<Float>(100)
                },
                nullptr, hit
            );
        }

        // A box of half the size around the point, of jade (a subsurface material)
        ObjectModel jadeBox(const std::string& name, const Float px, const Float halfSize = Half<Float>())
        {
            ObjectModel box;
            box.name = name;
            box.form.kind = FormKind::Box;
            box.placement.scale = Float3(halfSize);
            box.placement.translation = Float3(px, Zero<Float>(), Zero<Float>());
            box.material.type = MaterialType::Subsurface;
            box.material.color =
                Color::linearSRGB(static_cast<Float>(0.2), static_cast<Float>(0.6), static_cast<Float>(0.3));
            return box;
        }

        [[nodiscard]] primitives::AxisAlignedBoundingBox worldBounds(const raytracer::SceneObject& object)
        {
            return static_cast<const raytracer::GeometryNode&>(object)
                .includeInBounding(primitives::AxisAlignedBoundingBox{});
        }

        raytracer::Scene makeScene()
        {
            return raytracer::Scene{
                std::make_unique<raytracer::WideKDTreeTraverser<raytracer::SceneIntersection>>(),
                std::make_unique<raytracer::BruteForceSAHKDTreeBalancer>()
            };
        }
    }

    TEST_CLASS (SceneCompilerTest)
    {
        public
        :
        TEST_METHOD(buildsEmittersFirstThenTheObjects)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            compiler.apply(litScene());

            Assert::AreEqual(ASizeT{3}, scene.getLights().size(), L"lights", LINE_INFO());
            const auto& objects = scene.getSceneObjects();
            Assert::AreEqual(ASizeT{4}, objects.size(), L"two emitters and two objects", LINE_INFO());
            Assert::AreEqual(std::string{"sphere light"}, objects[0]->getId(), L"emitter", LINE_INFO());
            Assert::IsTrue(objects[0]->getEmittedLight() == scene.getLights()[1].get(), L"its light", LINE_INFO());
            Assert::IsTrue(objects[1]->getEmittedLight() == scene.getLights()[2].get(), L"box emitter", LINE_INFO());
            // each light knows its place, so that a hit on its emitter needs no search for it
            for (auto index = Zero<ASizeT>(); index < scene.getLights().size(); ++index)
            {
                Assert::AreEqual(index, scene.getLights()[index]->index, L"the light's index", LINE_INFO());
                Assert::AreEqual(index, scene.lightIndexOf(*scene.getLights()[index]), L"found by it", LINE_INFO());
            }
            // a stale index, and a light that isn't the scene's
            scene.getLights()[2]->index = Zero<ASizeT>();
            Assert::AreEqual(ASizeT{2}, scene.lightIndexOf(*scene.getLights()[2]), L"searched", LINE_INFO());
            auto foreign = raytracer::LightInfo();
            foreign.index = One<ASizeT>();
            Assert::AreEqual(ASizeT{3}, scene.lightIndexOf(foreign), L"not the scene's", LINE_INFO());
            Assert::AreEqual(std::string{"floor"}, objects[2]->getId(), L"objects after", LINE_INFO());

            const auto infos = compiler.objectInfos();
            Assert::AreEqual(ASizeT{2}, infos.size(), L"infos per model object", LINE_INFO());
            Assert::IsTrue(infos[0].compiled && infos[0].infinite, L"the plane", LINE_INFO());
            // the ball stands on y = -1
            Assert::AreEqual(
                NegativeOne<Float>(), infos[1].boundsMin[1], static_cast<Float>(1e-5), L"bottom anchor", LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), infos[1].boundsMax[1], static_cast<Float>(1e-5), L"its top", LINE_INFO());
        }

        TEST_METHOD(passIndicesNameTheModelsObjectsAndLights)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            compiler.apply(litScene());

            const auto& objects = scene.getSceneObjects();
            Assert::AreEqual(ASizeT{1}, lightOfPassIndex(objects[0]->getPassIndex()).value_or(9), L"sphere light",
                             LINE_INFO());
            Assert::AreEqual(ASizeT{2}, lightOfPassIndex(objects[1]->getPassIndex()).value_or(9), L"box light",
                             LINE_INFO());
            Assert::AreEqual(ASizeT{0}, objectOfPassIndex(objects[2]->getPassIndex()).value_or(9), L"floor",
                             LINE_INFO());
            Assert::AreEqual(ASizeT{1}, objectOfPassIndex(objects[3]->getPassIndex()).value_or(9), L"ball",
                             LINE_INFO());
            Assert::IsFalse(objectOfPassIndex(objects[0]->getPassIndex()).has_value(), L"no object", LINE_INFO());
            Assert::IsFalse(lightOfPassIndex(objects[3]->getPassIndex()).has_value(), L"no light", LINE_INFO());
            Assert::IsFalse(objectOfPassIndex(0).has_value(), L"the background: no object", LINE_INFO());
            Assert::IsFalse(lightOfPassIndex(0).has_value(), L"the background: no light", LINE_INFO());
        }

        TEST_METHOD(publishesTheBoundsOfLightsGlowingObjects)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);

            const auto infos = compiler.lightInfos();
            Assert::AreEqual(ASizeT{3}, infos.size(), L"infos per light", LINE_INFO());
            Assert::IsFalse(infos[0].compiled, L"a point light glows from nothing", LINE_INFO());
            Assert::IsTrue(infos[1].compiled && !infos[1].infinite, L"the sphere light's sphere", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.9), infos[1].boundsMin[0], static_cast<Float>(1e-5),
                L"its radius around its position", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(1.1), infos[1].boundsMax[2], static_cast<Float>(1e-5),
                L"its radius around its position", LINE_INFO()
            );
            Assert::AreEqual(
                -OneHalf<Float>(), infos[2].boundsMin[0], static_cast<Float>(1e-5), L"the softbox's half size",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(1.01), infos[2].boundsMax[1], static_cast<Float>(1e-5),
                L"the softbox's half thickness", LINE_INFO()
            );
            Assert::IsFalse(compiler.lightInfo(3).compiled, L"no such light", LINE_INFO());

            model.lights[1].position = Float3(Two<Float>(), One<Float>(), One<Float>());
            compiler.apply(model);
            Assert::AreEqual(
                static_cast<Float>(1.9), compiler.lightInfo(1).boundsMin[0], static_cast<Float>(1e-5),
                L"moved in place", LINE_INFO()
            );
            Assert::AreEqual(
                NegativeOne<Float>(), compiler.objectInfo(1).boundsMin[1], static_cast<Float>(1e-5), L"one object's",
                LINE_INFO()
            );
        }

        TEST_METHOD(updatesLightsInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);
            const auto* sphereLight = scene.getLights()[1].get();
            const auto* emitter = scene.getSceneObjects()[0].get();

            model.lights[1].position = Float3(Two<Float>(), One<Float>(), One<Float>());
            model.lights[1].brightness = static_cast<Float>(3);
            model.ambient.brightness = static_cast<Float>(0.25);
            compiler.apply(model);

            Assert::IsTrue(scene.getLights()[1].get() == sphereLight, L"the same light", LINE_INFO());
            Assert::IsTrue(scene.getSceneObjects()[0].get() == emitter, L"the same emitter", LINE_INFO());
            Assert::AreEqual(Two<Float>(), x(sphereLight->position), L"moved", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(3) * Pi<Float>(), luminance(convert<Float3>(sphereLight->emittance.rgb())),
                static_cast<Float>(1e-4), L"brighter", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.25), x(scene.getAmbientLight().rgb()), static_cast<Float>(1e-5), L"ambient",
                LINE_INFO()
            );
            // the emitter moved with its light: its bounds are around x = 2
            const auto bounds = static_cast<const raytracer::GeometryNode&>(*emitter)
                .includeInBounding(primitives::AxisAlignedBoundingBox{});
            Assert::AreEqual(
                static_cast<Float>(1.9), x(bounds.minimum), static_cast<Float>(1e-5), L"emitter moved", LINE_INFO()
            );
        }

        TEST_METHOD(anEditPublishesTheBoundsOfWhatItChanged)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);
            const auto before = compiler.objectBounds();
            Assert::AreEqual(ASizeT{2}, before.size(), L"per object", LINE_INFO());
            Assert::IsFalse(before[0].has_value(), L"a plane has none", LINE_INFO());

            model.objects.push_back(model.objects[1]);
            compiler.apply(model);
            model.objects[1].placement.translation = Float3(Two<Float>(), NegativeOne<Float>(), Zero<Float>());
            compiler.apply(model);
            const auto after = compiler.objectBounds();
            const auto infos = compiler.objectInfos();
            Assert::AreEqual(ASizeT{3}, after.size(), L"the new one too", LINE_INFO());
            Assert::AreEqual(
                x(before[1]->minimum) + Two<Float>(), x(after[1]->minimum), static_cast<Float>(1e-5), L"moved",
                LINE_INFO()
            );
            Assert::IsTrue(allTrue(after[2]->minimum == before[1]->minimum), L"stayed", LINE_INFO());
            for (const ASizeT index : {1, 2})
            {
                Assert::IsTrue(
                    allTrue(convert<Float3>(after[index]->minimum) == infos[index].boundsMin)
                        && allTrue(convert<Float3>(after[index]->maximum) == infos[index].boundsMax),
                    L"as the infos have them", LINE_INFO()
                );
            }
        }

        TEST_METHOD(movesObjectsInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);
            const auto* ball = scene.getSceneObjects()[3].get();

            model.objects[1].placement.translation[0] = One<Float>();
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"the same object", LINE_INFO());
            Assert::AreEqual(
                Half<Float>(), compiler.objectInfos()[1].boundsMin[0], static_cast<Float>(1e-5), L"moved", LINE_INFO()
            );
        }

        // A house on a small landscape, which clears its ground
        static SceneModel settledScene()
        {
            SceneModel model;
            ObjectModel landscape;
            landscape.name = "landscape";
            landscape.form = FormModel::of(FormKind::Landscape);
            landscape.form.landscape.resolution = 64;
            landscape.placement.translation = Float3(One<Float>(), Two<Float>(), Zero<Float>());
            landscape.placement.rotation = Float3(Zero<Float>(), static_cast<Float>(30), Zero<Float>());
            ClearingModel site;
            site.shape = ClearingShape::Objects;
            site.objects = {"house"};
            landscape.form.landscape.clearings = {site};
            model.objects.push_back(landscape);
            ObjectModel house;
            house.name = "house";
            house.form = FormModel::of(FormKind::Box);
            house.placement.scale = Float3(static_cast<Float>(0.6), static_cast<Float>(0.3), static_cast<Float>(0.4));
            house.placement.rotation = Float3(Zero<Float>(), static_cast<Float>(20), Zero<Float>());
            house.placement.translation = Float3(Zero<Float>(), static_cast<Float>(2.4), One<Float>());
            house.placement.anchor = Anchor::Bottom;
            model.objects.push_back(house);
            return model;
        }

        // How high the object's surface lies at a place, by a ray from above
        static Float heightAt(const raytracer::SceneObject& object, const Float px, const Float pz)
        {
            constexpr auto above = static_cast<Float>(20);
            raytracer::FacetIntersection hit;
            return above - hitDistance(object, Float4(px, above, pz, One<Float>()), -OneY<Float4>(), hit);
        }

        TEST_METHOD(landscapesClearTheGroundOfTheObjectsTheyName)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            compiler.apply(model);
            // in the model's order, though the landscape is generated after the house
            Assert::AreEqual(std::string{"landscape"}, scene.getSceneObjects()[0]->getId(), L"first", LINE_INFO());
            const auto* const ground = scene.getSceneObjects()[0].get();
            const auto levelUnderHouse = [&]
            {
                const auto& placement = model.objects[1].placement;
                for (const auto& [u, v] : {std::pair{0.0, 0.0}, {-1.0, -1.0}, {1.0, -1.0}, {1.0, 1.0}, {-1.0, 1.0}})
                {
                    const auto at = orientationOf(placement.rotation) * Float4(
                        static_cast<Float>(u) * x(placement.scale), Zero<Float>(),
                        static_cast<Float>(v) * z(placement.scale), Zero<Float>()
                    );
                    Assert::AreEqual(
                        y(placement.translation),
                        heightAt(*ground, x(placement.translation) + x(at), z(placement.translation) + z(at)),
                        static_cast<Float>(1e-4), L"level under the house", LINE_INFO()
                    );
                }
            };
            levelUnderHouse();
            const auto info = compiler.objectInfo(0);
            Assert::IsTrue(info.landscape.has_value(), L"its info", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.4), info.landscape->clearingHeights.at(0).value(), static_cast<Float>(1e-5),
                L"above its sea", LINE_INFO()
            );
            Assert::IsTrue(info.landscape->bytes > Zero<ASizeT>() && info.landscape->seconds > 0.0, L"its costs",
                           LINE_INFO());
            Assert::IsFalse(compiler.objectInfo(1).landscape.has_value(), L"the house has none", LINE_INFO());

            // the clearing follows the house: up, aside and turned
            const auto before = heightAt(*ground, Zero<Float>(), One<Float>());
            model.objects[1].placement.translation =
                Float3(static_cast<Float>(2.5), static_cast<Float>(2.9), static_cast<Float>(-1.5));
            model.objects[1].placement.rotation = Float3(Zero<Float>(), static_cast<Float>(75), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == ground, L"in place", LINE_INFO());
            levelUnderHouse();
            Assert::IsTrue(
                std::abs(heightAt(*ground, Zero<Float>(), One<Float>()) - before) > static_cast<Float>(1e-3),
                L"the hills are back where it stood", LINE_INFO()
            );
            Assert::AreEqual(ASizeT{1}, resources.counts().landscapes, L"the one before is gone", LINE_INFO());

            // and the landscape's own place
            model.objects[0].placement.translation = Float3(Two<Float>(), One<Float>(), Half<Float>());
            compiler.apply(model);
            levelUnderHouse();

            // what it doesn't name moves without it
            const auto* const mesh = ground->getForm();
            model.objects[0].form.landscape.clearings[0].objects = {"shed"};
            compiler.apply(model);
            Assert::IsFalse(ground->getForm() == mesh, L"no house to clear for", LINE_INFO());
            const auto* const plain = ground->getForm();
            Assert::IsFalse(
                compiler.objectInfo(0).landscape->clearingHeights.at(0).has_value(), L"levels nothing", LINE_INFO()
            );
            model.objects[1].placement.translation = One<Float3>();
            compiler.apply(model);
            Assert::IsTrue(ground->getForm() == plain, L"the same ground", LINE_INFO());
        }

        // Cuts: a pit with walls of its own, a cellar under the house that follows it; over the seeds no ground in them
        // While it is dragged a fine landscape has a rough mesh of the same ground, then its full one again
        TEST_METHOD(anEditThatOthersFollowGivesARoughLandscape)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            Assert::IsFalse(SceneCompiler::hasQuickForms(model), L"coarse as it is", LINE_INFO());
            auto& landscape = model.objects[0].form.landscape;
            landscape.resolution = 300;
            Assert::IsTrue(SceneCompiler::hasQuickForms(model), L"a finer one", LINE_INFO());
            const auto heights = [&]
            {
                std::vector<Float> found;
                for (auto index = 0; index < 64; ++index)
                {
                    // (away from the edges)
                    found.push_back(heightAt(
                        *scene.getSceneObjects()[0], static_cast<Float>(0.8 * (index % 8) - 1.8),
                        static_cast<Float>(0.8 * (index / 8) - 2.8)
                    ));
                }
                return found;
            };
            const auto rough = [&]
            {
                compiler.apply(std::make_shared<const SceneModel>(model), true);
                return heights();
            };
            const auto full = [&]
            {
                compiler.apply(std::make_shared<const SceneModel>(model));
                return heights();
            };
            const auto first = full();
            const auto fullFaces = compiler.objectInfo(0).faces;
            for (const auto seed : {7, 8})
            {
                landscape.seed = seed;
                const auto dragged = rough();
                Assert::IsTrue(compiler.objectInfo(0).faces * 6 < fullFaces, L"far fewer facets", LINE_INFO());
                const auto settled = full();
                Assert::AreEqual(fullFaces, compiler.objectInfo(0).faces, L"all of them again", LINE_INFO());
                auto apart = Zero<Float>();
                auto other = Zero<Float>();
                for (auto index = Zero<ASizeT>(); index < settled.size(); ++index)
                {
                    apart += std::abs(dragged[index] - settled[index]);
                    other += std::abs(first[index] - settled[index]);
                }
                Assert::IsTrue(apart < static_cast<Float>(0.1) * other, L"the same hills", LINE_INFO());
            }
        }

        TEST_METHOD(cutsAreTakenOutOfTheLandscape)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            auto& landscape = model.objects[0];
            LandscapeCutModel pit;
            pit.solid.form = FormModel::of(FormKind::Box);
            pit.solid.placement.scale = Float3(Half<Float>(), Two<Float>(), Half<Float>());
            pit.solid.placement.translation = Float3(static_cast<Float>(3), One<Float>(), static_cast<Float>(-3));
            pit.solid.material = MaterialModel{};
            pit.solid.material->color = Color::linearSRGB(One<Float>(), Zero<Float>(), Zero<Float>());
            LandscapeCutModel cellar;
            cellar.shape = CutShape::Objects;
            cellar.objects = {"house"};
            cellar.margin = static_cast<Float>(0.05);
            landscape.form.landscape.cuts = {pit, cellar};
            landscape.form.landscape.depth = Two<Float>();
            // the house stands half in the ground
            landscape.form.landscape.clearings[0].height = static_cast<Float>(0.7);
            const auto inWorld = [&](const Float4& at)
            {
                return convert<Float4>(landscape.placement.translation)
                    + orientationOf(landscape.placement.rotation) * at;
            };
            const auto pitFloor = y(landscape.placement.translation) - One<Float>();
            for (auto seed = 1; seed < 9; ++seed)
            {
                landscape.form.landscape.seed = seed;
                compiler.apply(model);
                const auto& ground = *scene.getSceneObjects()[0];
                const auto info = compiler.objectInfo(0);
                Assert::IsTrue(info.landscape && !info.landscape->cutsMissing, L"cut", LINE_INFO());
                Assert::AreEqual(ASizeT{1}, ground.getOperandMaterials().size(), L"the pit's walls", LINE_INFO());
                Assert::IsTrue(info.faces > ASizeT{8000}, L"the mesh's faces", LINE_INFO());
                for (const auto& [u, v] : {std::pair{0.0, 0.0}, {-0.45, 0.45}, {0.45, 0.4}, {0.3, -0.45}})
                {
                    const auto at = inWorld(
                        Float4(static_cast<Float>(3 + u), Zero<Float>(), static_cast<Float>(-3 + v), Zero<Float>())
                    );
                    raytracer::FacetIntersection hit;
                    const auto above = static_cast<Float>(20);
                    const auto height = above - hitDistance(
                        ground, Float4(x(at), above, z(at), One<Float>()), -OneY<Float4>(), hit
                    );
                    Assert::AreEqual(pitFloor, height, static_cast<Float>(1e-4), L"the pit's floor", LINE_INFO());
                    Assert::AreEqual(UInt_32{1}, hit.material, L"in its material", LINE_INFO());
                }
                const auto& house = model.objects[1].placement;
                Assert::AreEqual(
                    y(house.translation) - cellar.margin, heightAt(ground, x(house.translation), z(house.translation)),
                    static_cast<Float>(1e-4), L"the cellar's floor under the house", LINE_INFO()
                );
            }

            // it follows the house, in place, with its walls beside those of the house
            const auto* const object = scene.getSceneObjects()[0].get();
            const auto* const mesh = dynamic_cast<const raytracer::CutMesh&>(*object->getForm()).getMesh().getGraph();
            model.objects[1].placement.translation = Float3(One<Float>(), static_cast<Float>(2.2), Two<Float>());
            landscape.form.landscape.clearings.clear();
            compiler.apply(model);
            const auto& house = model.objects[1].placement;
            const auto cellarFloor = [&]
            {
                return heightAt(*object, x(house.translation), z(house.translation));
            };
            Assert::IsTrue(scene.getSceneObjects()[0].get() == object, L"in place", LINE_INFO());
            Assert::AreEqual(y(house.translation) - cellar.margin, cellarFloor(), static_cast<Float>(1e-4), L"moved",
                             LINE_INFO());
            Assert::IsFalse(
                dynamic_cast<const raytracer::CutMesh&>(*object->getForm()).getMesh().getGraph() == mesh,
                L"without the clearing another ground", LINE_INFO()
            );
            const auto* const cleared = &dynamic_cast<const raytracer::CutMesh&>(*object->getForm()).getMesh();
            const auto side = orientationOf(house.rotation)
                * Float4(x(house.scale) + static_cast<Float>(0.025), Zero<Float>(), Zero<Float>(), Zero<Float>());
            Assert::AreEqual(
                y(house.translation) - cellar.margin,
                heightAt(*object, x(house.translation) + x(side), z(house.translation) + z(side)),
                static_cast<Float>(1e-4), L"the gap beside its wall", LINE_INFO()
            );
            model.objects[1].placement.translation[1] -= static_cast<Float>(0.1);
            compiler.apply(model);
            Assert::AreEqual(y(house.translation) - cellar.margin, cellarFloor(), static_cast<Float>(1e-4), L"deeper",
                             LINE_INFO());
            Assert::IsTrue(
                &dynamic_cast<const raytracer::CutMesh&>(*object->getForm()).getMesh() == cleared,
                L"the ground is the same", LINE_INFO()
            );

            // another material of its walls, a cut less, none
            landscape.form.landscape.cuts[0].solid.material->type = MaterialType::Emissive;
            compiler.apply(model);
            Assert::IsTrue(object->getOperandMaterials().at(0).emittance != nullptr, L"glowing", LINE_INFO());
            landscape.form.landscape.cuts.erase(landscape.form.landscape.cuts.begin());
            compiler.apply(model);
            Assert::IsTrue(object->getOperandMaterials().empty(), L"none left", LINE_INFO());
            landscape.form.landscape.cuts.clear();
            compiler.apply(model);
            Assert::IsTrue(object->getForm() == cleared, L"the mesh alone", LINE_INFO());

            // what doesn't cut leaves it whole
            LandscapeCutModel open;
            open.solid.form = FormModel::of(FormKind::Mesh);
            open.solid.form.mesh = "no such";
            landscape.form.landscape.cuts = {open};
            compiler.apply(model);
            Assert::IsTrue(object->getForm() == cleared, L"whole", LINE_INFO());
            Assert::IsTrue(compiler.objectInfo(0).landscape->cutsMissing, L"which it tells", LINE_INFO());
        }

        // What stands on the ground stands on a cut's floor, plants stay out of its opening, a torn out tree's pit and
        // the cut's walls have a material each
        TEST_METHOD(cutsOpenTheGroundUnderWhatStandsOnIt)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = plantedScene();
            model.objects[0].form.landscape.depth = Two<Float>();
            LandscapeCutModel pit;
            pit.solid.form = FormModel::of(FormKind::Cylinder);
            pit.solid.placement.scale = Float3(One<Float>(), static_cast<Float>(3), One<Float>());
            pit.solid.placement.translation = Float3(static_cast<Float>(2.5), Two<Float>(), static_cast<Float>(-2.5));
            pit.solid.material = MaterialModel{};
            model.objects[0].form.landscape.cuts = {pit};
            const auto placement = model.objects[0].placement;
            const auto middle = convert<Float4>(placement.translation) + orientationOf(placement.rotation)
                * Float4(static_cast<Float>(2.5), Zero<Float>(), static_cast<Float>(-2.5), Zero<Float>());
            ObjectModel crate;
            crate.name = "crate";
            crate.form = FormModel::of(FormKind::Box);
            crate.placement.scale = Float3(static_cast<Float>(0.1));
            crate.placement.anchor = Anchor::Ground;
            crate.placement.translation = Float3(x(middle), Zero<Float>(), z(middle));
            model.objects.push_back(crate);
            compiler.apply(model);
            Assert::AreEqual(
                y(placement.translation) - One<Float>(), y(compiler.objectInfo(2).boundsMin), static_cast<Float>(1e-4),
                L"on the pit's floor", LINE_INFO()
            );
            const auto plants = compiler.objectInfo(0).landscape->plants;
            Assert::IsTrue(plants[0].count > ASizeT{10} && plants[1].count > ASizeT{10}, L"plants", LINE_INFO());
            const auto& objects = scene.getSceneObjects();
            for (auto index = ASizeT{3}; index < objects.size(); ++index)
            {
                const auto& at = objects[index]->getTransform().translation;
                Assert::IsTrue(
                    std::hypot(x(at) - x(middle), z(at) - z(middle)) > One<Float>(), L"beside the pit", LINE_INFO()
                );
            }

            // the plants grow over it once it is closed, and the crate stands on the ground
            const auto count = plants[0].count + plants[1].count;
            model.objects[0].form.landscape.cuts.clear();
            compiler.apply(model);
            const auto closed = compiler.objectInfo(0).landscape->plants;
            Assert::IsTrue(closed[0].count + closed[1].count > count, L"more of them", LINE_INFO());
            Assert::IsTrue(
                y(compiler.objectInfo(2).boundsMin) > y(placement.translation) - Half<Float>(), L"up again", LINE_INFO()
            );
        }

        TEST_METHOD(landscapesChangeInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            compiler.apply(model);
            const auto* const ground = scene.getSceneObjects()[0].get();
            const auto highest = compiler.objectInfo(0).landscape->highest;
            model.objects[0].form.landscape.height = static_cast<Float>(4);
            model.objects[0].form.landscape.resolution = 32;
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == ground, L"in place", LINE_INFO());
            const auto info = compiler.objectInfo(0);
            Assert::IsTrue(info.landscape->highest > Two<Float>() * highest, L"higher", LINE_INFO());
            Assert::AreEqual(ASizeT{2 * 32 * 32 + 6 * 64}, info.faces, L"coarser", LINE_INFO());
            Assert::AreEqual(
                Two<Float>() + info.landscape->highest, y(info.boundsMax), static_cast<Float>(1e-4),
                L"its sea at its place", LINE_INFO()
            );
            // the scene's graph knows its new bounds
            raytracer::SceneIntersection hit;
            const primitives::RayCast rayCast{
                primitives::Ray{
                    Float4(static_cast<Float>(-50), y(info.boundsMin) + static_cast<Float>(0.01), Zero<Float>(),
                           One<Float>()),
                    OneX<Float4>()
                },
                primitives::cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)
            };
            Assert::IsTrue(
                scene.findNearestIntersection(rayCast, nullptr, hit) < static_cast<Float>(100), L"found", LINE_INFO()
            );

            // the bottom anchor doesn't lift it
            const auto placed = compiler.objectInfo(0).boundsMin;
            model.objects[0].placement.anchor = Anchor::Bottom;
            compiler.apply(model);
            Assert::IsTrue(allTrue(placed == compiler.objectInfo(0).boundsMin), L"by its sea", LINE_INFO());
        }

        TEST_METHOD(landscapesAreOperandsLightsAndFogs)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            auto landscape = FormModel::of(FormKind::Landscape);
            landscape.landscape.resolution = 16;
            // a round piece of a landscape
            ObjectModel piece;
            piece.name = "piece";
            piece.form = FormModel::of(FormKind::CSG);
            piece.form.operation = raytracer::CSGOperation::Intersection;
            piece.form.operands[0].form = landscape;
            piece.form.operands[1] = FormOperandModel{FormModel::of(FormKind::Cylinder), {}};
            piece.form.operands[1].placement.scale = Float3(static_cast<Float>(3));
            model.objects = {piece};
            LightModel glow;
            glow.type = LightType::Form;
            glow.form = landscape;
            model.lights = {glow};
            FogModel mist;
            mist.shape = raytracer::FogShape::Form;
            mist.form = landscape;
            model.fogs = {mist};
            compiler.apply(model);
            Assert::IsTrue(compiler.objectInfo(0).compiled, L"an operand", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(0).compiled, L"a light", LINE_INFO());
            Assert::IsTrue(scene.getLights()[0]->isForm(), L"with shadows", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.getFog()->count(), L"a fog", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, resources.counts().landscapes, L"all the same one", LINE_INFO());

            // each changes on its own, and nothing is left behind
            for (auto seed = 2; seed < 5; ++seed)
            {
                model.fogs[0].form.landscape.seed = seed;
                compiler.apply(model);
            }
            model.lights[0].form.landscape.seed = 7;
            compiler.apply(model);
            model.objects[0].form.operands[0].form.landscape.seed = 8;
            compiler.apply(model);
            Assert::IsTrue(compiler.objectInfo(0).compiled && compiler.lightInfo(0).compiled, L"still", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, resources.counts().landscapes, L"one each", LINE_INFO());

            // with a cut each
            LandscapeCutModel pit;
            pit.solid.placement.translation = OneY<Float3>();
            model.fogs[0].form.landscape.cuts = {pit};
            model.lights[0].form.landscape.cuts = {pit};
            model.objects[0].form.operands[0].form.landscape.cuts = {pit};
            compiler.apply(model);
            Assert::IsTrue(compiler.objectInfo(0).compiled && compiler.lightInfo(0).compiled, L"cut", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.getFog()->count(), L"a fog with a hole", LINE_INFO());
            Assert::IsNotNull(
                dynamic_cast<const raytracer::CutMesh*>(
                    &dynamic_cast<const raytracer::CSGNode&>(*scene.getSceneObjects().back()->getForm())
                         .getFirst().getForm()
                ), L"an operand with a hole", LINE_INFO()
            );
        }

        // A bush small enough to grow in every test
        static PlantModel smallTree()
        {
            auto plant = treePreset(TreePreset::Bush);
            plant.form.tree.stems = 3;
            plant.form.tree.branches[0].count = 4;
            plant.form.tree.leaves.count = 5;
            plant.form.tree.detail = 4;
            return plant;
        }

        TEST_METHOD(treesChangeInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel tree;
            tree.name = "bush";
            const auto plant = smallTree();
            tree.form = plant.form;
            tree.material = plant.material;
            tree.meshMaterials = plant.meshMaterials;
            tree.placement.translation = Float3(One<Float>(), Two<Float>(), Zero<Float>());
            model.objects = {tree};
            compiler.apply(model);
            const auto* const object = scene.getSceneObjects().at(0).get();
            const auto* const grown = object->getForm();
            const auto info = compiler.objectInfo(0);
            Assert::IsTrue(info.compiled && info.tree.has_value(), L"its info", LINE_INFO());
            Assert::IsTrue(info.tree->branches > ASizeT{3} && info.tree->leaves > Zero<ASizeT>(), L"its parts",
                           LINE_INFO());
            Assert::IsTrue(info.tree->bytes > Zero<ASizeT>() && info.tree->seconds > 0.0, L"its costs", LINE_INFO());
            Assert::IsFalse(info.tree->limited || info.landscape.has_value(), L"whole", LINE_INFO());
            const auto& materials = object->getOperandMaterials();
            Assert::AreEqual(ASizeT{1}, materials.size(), L"its leaves' material", LINE_INFO());
            Assert::IsTrue(materials[0].translucency != nullptr, L"lets light through", LINE_INFO());

            // another one of its kind, in the same object
            model.objects[0].form.tree.seed = 2;
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects().at(0).get() == object, L"in place", LINE_INFO());
            Assert::IsFalse(object->getForm() == grown, L"grown anew", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, resources.counts().trees, L"the one before is gone", LINE_INFO());

            // bare, and with leaves again
            model.objects[0].form.tree.leaves.count = 0;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{}, compiler.objectInfo(0).tree->leaves, L"bare", LINE_INFO());
            Assert::AreEqual(ASizeT{}, object->getOperandMaterials().size(), L"no leaves", LINE_INFO());
            model.objects[0].form.tree.leaves.count = 3;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, object->getOperandMaterials().size(), L"leaves", LINE_INFO());

            // the bottom anchor leaves its roots in the ground
            const auto placed = compiler.objectInfo(0).boundsMin;
            model.objects[0].placement.anchor = Anchor::Bottom;
            compiler.apply(model);
            Assert::IsTrue(allTrue(placed == compiler.objectInfo(0).boundsMin), L"by its foot", LINE_INFO());
        }

        TEST_METHOD(treesAreLights)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel glow;
            glow.type = LightType::Form;
            glow.form = smallTree().form;
            model.lights = {glow};
            compiler.apply(model);
            Assert::IsTrue(compiler.lightInfo(0).compiled, L"compiled", LINE_INFO());
            Assert::IsTrue(scene.getLights()[0]->isForm(), L"with shadows", LINE_INFO());
            model.lights[0].form.tree.seed = 3;
            compiler.apply(model);
            Assert::IsTrue(compiler.lightInfo(0).compiled && scene.getLights()[0]->isForm(), L"another", LINE_INFO());
        }

        TEST_METHOD(objectsStandOnTheGround)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            // (the house clears nothing here)
            model.objects[0].form.landscape.clearings.clear();
            auto& house = model.objects[1];
            house.placement.anchor = Anchor::Ground;
            house.placement.translation = Float3(static_cast<Float>(0.7), static_cast<Float>(0.25), Half<Float>());
            compiler.apply(model);
            const auto* const ground = scene.getSceneObjects()[0].get();
            const auto stands = [&](const wchar_t* const message)
            {
                const auto& translation = model.objects[1].placement.translation;
                Assert::AreEqual(
                    heightAt(*ground, x(translation), z(translation)) + y(translation),
                    y(compiler.objectInfo(1).boundsMin), static_cast<Float>(1e-4), message, LINE_INFO()
                );
            };
            stands(L"as high above the ground as it says");
            const auto before = y(compiler.objectInfo(1).boundsMin);
            model.objects[0].form.landscape.seed = 12;
            compiler.apply(model);
            stands(L"on other hills");
            Assert::IsTrue(
                std::abs(before - y(compiler.objectInfo(1).boundsMin)) > static_cast<Float>(1e-3), L"moved", LINE_INFO()
            );
            model.objects[0].placement.translation = Float3(One<Float>(), static_cast<Float>(5), One<Float>());
            compiler.apply(model);
            stands(L"on the moved landscape");
            model.objects[1].placement.translation = Float3(NegativeOne<Float>(), Zero<Float>(), Two<Float>());
            compiler.apply(model);
            stands(L"at another place");
            // the scene's graph follows it
            raytracer::SceneIntersection hit;
            const auto& foot = model.objects[1].placement.translation;
            const primitives::RayCast down{
                primitives::Ray{Float4(x(foot), static_cast<Float>(50), z(foot), One<Float>()), -OneY<Float4>()},
                primitives::cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)
            };
            Assert::AreEqual(
                static_cast<Float>(50) - y(compiler.objectInfo(1).boundsMax),
                scene.findNearestIntersection(down, nullptr, hit), static_cast<Float>(1e-4), L"its roof", LINE_INFO()
            );

            // the ground is levelled under what stands on it, and stays when nothing changes
            ClearingModel site;
            site.shape = ClearingShape::Objects;
            site.objects = {"house"};
            model.objects[0].form.landscape.clearings = {site};
            compiler.apply(model);
            stands(L"on its clearing");
            const auto level = compiler.objectInfo(0).landscape->clearingHeights.at(0);
            Assert::IsTrue(level.has_value(), L"a clearing", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(5) + *level, y(compiler.objectInfo(1).boundsMin), static_cast<Float>(1e-4),
                L"at its height", LINE_INFO()
            );
            const auto* const levelled = ground->getForm();
            model.objects[1].placement.translation += OneY<Float3>();
            compiler.apply(model);
            stands(L"above it");
            Assert::IsTrue(ground->getForm() == levelled, L"the same ground", LINE_INFO());

            // the same scene built anew
            auto otherScene = makeScene();
            SceneCompiler other{otherScene, resources};
            other.apply(model);
            Assert::IsTrue(
                allTrue(other.objectInfo(1).boundsMin == compiler.objectInfo(1).boundsMin), L"the same place",
                LINE_INFO()
            );

            // beside every landscape the ground is at 0
            model.objects[1].placement.translation = Float3(static_cast<Float>(100), Half<Float>(), Zero<Float>());
            compiler.apply(model);
            Assert::AreEqual(
                Half<Float>(), y(compiler.objectInfo(1).boundsMin), static_cast<Float>(1e-5), L"no landscape",
                LINE_INFO()
            );
            model.objects.erase(model.objects.begin());
            compiler.apply(model);
            Assert::AreEqual(
                Half<Float>(), y(compiler.objectInfo(0).boundsMin), static_cast<Float>(1e-5), L"none at all",
                LINE_INFO()
            );
        }

        // Small bushes and stones on the settled scene's landscape
        static SceneModel plantedScene()
        {
            auto model = settledScene();
            PlantsModel bushes;
            bushes.name = "bushes";
            bushes.plant = smallTree();
            bushes.variants = 2;
            bushes.density = static_cast<Float>(0.8);
            bushes.spacing = static_cast<Float>(0.3);
            bushes.leastSize = static_cast<Float>(0.1);
            bushes.mostSize = static_cast<Float>(0.2);
            PlantsModel stones;
            stones.name = "stones";
            stones.plant.form = FormModel::of(FormKind::Box);
            stones.density = One<Float>();
            stones.spacing = static_cast<Float>(0.2);
            stones.leastSize = static_cast<Float>(0.03);
            stones.mostSize = static_cast<Float>(0.05);
            model.objects[0].plants = {bushes, stones};
            return model;
        }

        TEST_METHOD(plantsGrowOnTheGroundBesideTheClearings)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = plantedScene();
            for (auto seed = 1; seed < 13; ++seed)
            {
                // the first apply builds the scene, the others change it in place
                model.objects[0].form.landscape.seed = seed;
                model.objects[0].plants[0].seed = seed + 20;
                compiler.apply(model);
                const auto& objects = scene.getSceneObjects();
                const auto counts = compiler.objectInfo(0).landscape->plants;
                Assert::AreEqual(ASizeT{2}, counts.size(), L"two kinds", LINE_INFO());
                Assert::IsTrue(counts[0].count > ASizeT{10} && counts[1].count > ASizeT{10}, L"some of each",
                               LINE_INFO());
                Assert::AreEqual(ASizeT{2} + counts[0].count + counts[1].count, objects.size(), L"objects",
                                 LINE_INFO());
                const auto& ground = *objects[0];
                const auto& site = model.objects[1].placement;
                const auto toSite = inverse(orientationOf(site.rotation));
                std::set<const raytracer::Form*> forms;
                for (auto index = ASizeT{2}; index < objects.size(); ++index)
                {
                    const auto& plant = *objects[index];
                    const auto stone = plant.getId() == "stones";
                    const auto bounds = worldBounds(plant);
                    const auto& at = plant.getTransform().translation;
                    Assert::AreEqual(
                        heightAt(ground, x(at), z(at)), stone ? y(bounds.minimum) : y(at), static_cast<Float>(1e-4),
                        L"on the ground", LINE_INFO()
                    );
                    // none reaches into the house, not with its leaves either
                    const auto offset = toSite * convert<Float4>(at - site.translation);
                    const auto reach = stone ? std::sqrt(Two<Float>()) * x(plant.getTransform().scale)
                                             : crownRadius(*plant.getForm(), plant.getTransform().scale);
                    const auto beyondX = std::max(std::abs(x(offset)) - x(site.scale), Zero<Float>());
                    const auto beyondZ = std::max(std::abs(z(offset)) - z(site.scale), Zero<Float>());
                    Assert::IsTrue(
                        std::hypot(beyondX, beyondZ) > reach - static_cast<Float>(1e-4), L"beside the house",
                        LINE_INFO()
                    );
                    Assert::IsTrue(plant.getPassIndex() == ground.getPassIndex(), L"the landscape's", LINE_INFO());
                    if (!stone)
                    {
                        forms.insert(plant.getForm());
                    }
                }
                Assert::AreEqual(ASizeT{2}, forms.size(), L"two bushes, borrowed by all", LINE_INFO());
                Assert::IsTrue(counts[0].bytes > Zero<ASizeT>() && counts[1].bytes == Zero<ASizeT>(), L"meshes",
                               LINE_INFO());
                Assert::AreEqual(ASizeT{1}, counts[0].meshMaterials.size(), L"their leaves", LINE_INFO());
                Assert::AreEqual(ASizeT{2}, resources.counts().trees, L"no more of them", LINE_INFO());
            }
        }

        TEST_METHOD(plantsChangeInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = plantedScene();
            compiler.apply(model);
            const auto& objects = scene.getSceneObjects();
            const auto count = objects.size();
            const auto* const first = objects[2].get();
            const auto places = [&]
            {
                std::vector<Float3> found;
                for (auto index = ASizeT{2}; index < objects.size(); ++index)
                {
                    found.push_back(objects[index]->getTransform().translation);
                }
                return found;
            };
            const auto same = [](const std::vector<Float3>& a, const std::vector<Float3>& b)
            {
                return std::ranges::equal(a, b, [](const Float3& one, const Float3& other)
                {
                    return allTrue(one == other);
                });
            };
            const auto before = places();

            // a material: the same plants in another colour
            model.objects[0].plants[0].plant.material.color =
                Color::linearSRGB(One<Float>(), Zero<Float>(), Zero<Float>());
            model.objects[0].plants[0].name = "red bushes";
            compiler.apply(model);
            Assert::IsTrue(objects[2].get() == first && same(before, places()), L"the same plants", LINE_INFO());
            const auto diffusion = first->getDiffusionShader()->sample(*first, raytracer::FacetIntersection{});
            Assert::IsTrue(x(diffusion) == One<Float>() && y(diffusion) == Zero<Float>(), L"red", LINE_INFO());

            // the house alone: another clearing, so other ground and places
            model.objects[1].placement.translation += Float3(static_cast<Float>(1.5), Zero<Float>(), Zero<Float>());
            compiler.apply(model);
            Assert::IsFalse(same(before, places()), L"they make room", LINE_INFO());
            model.objects[1].placement.translation -= Float3(static_cast<Float>(1.5), Zero<Float>(), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(same(before, places()), L"and come back", LINE_INFO());

            // an object that nothing is cleared for doesn't change them
            const auto* const standing = objects[2].get();
            model.objects[1].material.type = MaterialType::Metal;
            compiler.apply(model);
            Assert::IsTrue(objects[2].get() == standing, L"untouched", LINE_INFO());

            // the landscape alone (nothing to clear any more): they go with it, upright on it, as large as it is
            model.objects[0].form.landscape.clearings.clear();
            compiler.apply(model);
            const auto level = places();
            const auto scale = y(objects[2]->getTransform().scale);
            const auto* const kept = objects[2].get();
            auto& placement = model.objects[0].placement;
            const auto former = placement;
            placement.translation = Float3(static_cast<Float>(-3), One<Float>(), Two<Float>());
            placement.rotation = Float3(static_cast<Float>(25), static_cast<Float>(50), static_cast<Float>(-10));
            placement.scale = Float3(Two<Float>());
            compiler.apply(model);
            Assert::IsTrue(objects[2].get() == kept, L"the same", LINE_INFO());
            const auto turnedBack = orientationOf(former.rotation) * inverse(orientationOf(placement.rotation));
            const auto moved = places();
            Assert::AreEqual(level.size(), moved.size(), L"as many", LINE_INFO());
            for (auto index = Zero<ASizeT>(); index < level.size(); ++index)
            {
                const auto offset = turnedBack * convert<Float4>(moved[index] - placement.translation);
                Assert::IsTrue(
                    length3(offset * Half<Float4>() - convert<Float4>(level[index] - former.translation))
                    < static_cast<Float>(1e-4), L"with the landscape", LINE_INFO()
                );
            }
            Assert::AreEqual(Two<Float>() * scale, y(objects[2]->getTransform().scale), static_cast<Float>(1e-5),
                             L"as large", LINE_INFO());
            const auto up = orientationOf(objects[2]->getTransform().rotation) * OneY<Float4>();
            const auto landscapeUp = orientationOf(placement.rotation) * OneY<Float4>();
            Assert::AreEqual(
                One<Float>(), dot3(up, landscapeUp) / length3(up), static_cast<Float>(1e-5), L"upright on it",
                LINE_INFO()
            );

            // fewer, none, and back, as built anew
            model.objects[0].placement = former;
            model.objects[0].plants[0].density = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(objects.size() < count, L"stones alone", LINE_INFO());
            Assert::AreEqual(ASizeT{}, compiler.objectInfo(0).landscape->plants[0].count, L"no bushes", LINE_INFO());
            model.objects[0].plants.clear();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, objects.size(), L"none", LINE_INFO());
            Assert::AreEqual(ASizeT{}, resources.counts().trees, L"no trees left", LINE_INFO());
            compiler.apply(plantedScene());
            Assert::IsTrue(same(before, places()), L"all again", LINE_INFO());
        }

        // A storm over the plants, and dead ones among them: other forms for those that it felled, in place, and back
        TEST_METHOD(aStormFellsPlantsInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = plantedScene();
            auto& bushes = model.objects[0].plants[0];
            bushes.plant = treePreset(TreePreset::Conifer);
            bushes.variants = 2;
            auto& tree = bushes.plant.form.tree;
            tree.height = One<Float>();
            tree.trunkRadius = static_cast<Float>(0.01);
            tree.branches[0].count = 12;
            tree.branches[1].count = 4;
            bushes.leastSize = static_cast<Float>(0.5);
            bushes.mostSize = static_cast<Float>(0.5);
            compiler.apply(model);
            const auto& objects = scene.getSceneObjects();
            const auto places = [&]
            {
                std::vector<Float3> found;
                for (auto index = ASizeT{2}; index < objects.size(); ++index)
                {
                    found.push_back(objects[index]->getTransform().translation);
                }
                return found;
            };
            const auto trees = [&] { return compiler.objectInfo(0).landscape->plants[0]; };
            const auto before = places();
            Assert::IsTrue(trees().snapped + trees().uprooted + trees().dead == Zero<ASizeT>(), L"none", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, trees().meshes, L"two meshes", LINE_INFO());

            model.objects[0].storm.speed = static_cast<Float>(22);
            model.objects[0].storm.yearsAgo = static_cast<Float>(5);
            bushes.dead = static_cast<Float>(0.3);
            compiler.apply(model);
            const auto info = trees();
            Assert::AreEqual(before.size() + ASizeT{2}, objects.size(), L"as many", LINE_INFO());
            Assert::IsTrue(info.uprooted > Zero<ASizeT>() && info.dead > Zero<ASizeT>(), L"some", LINE_INFO());
            Assert::IsTrue(info.meshes > ASizeT{2} && info.meshes == resources.counts().trees, L"meshes", LINE_INFO());
            const auto named = [&](const char* const name)
            {
                return std::ranges::count(info.meshMaterials, name, &MeshMaterialModel::name);
            };
            Assert::IsTrue(
                named(TreeModel::LeavesMaterial) == 1 && named(TreeModel::DeadLeavesMaterial) == 1
                && named(TreeModel::WoodMaterial) == 1 && named(TreeModel::EarthMaterial) == 1, L"each once",
                LINE_INFO()
            );
            auto lying = Zero<ASizeT>();
            for (auto index = ASizeT{2}; index < objects.size(); ++index)
            {
                const auto& plant = *objects[index];
                if (plant.getId() == "stones")
                {
                    continue;
                }
                const auto bounds = worldBounds(plant);
                const auto extent = bounds.maximum - bounds.minimum;
                lying += std::hypot(x(extent), z(extent)) > static_cast<Float>(0.45) ? 1 : 0;
                // (one beside a pit may stand in it or on its mound)
                const auto shift = plant.getTransform().translation - before[index - 2];
                Assert::IsTrue(
                    allTrue(abs(shift) <= Float3(Zero<Float>(), static_cast<Float>(0.02), Zero<Float>())),
                    L"at its place", LINE_INFO()
                );
            }
            Assert::IsTrue(lying >= info.uprooted, L"lying", LINE_INFO());

            // where they were torn out the ground shows its earth: a material of its own, which another replaces
            Assert::AreEqual(ASizeT{1}, compiler.objectInfo(0).meshMaterials.size(), L"earth", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, objects[0]->getOperandMaterials().size(), L"its shaders", LINE_INFO());

            // a colour of the withered leaves alone
            bushes.plant.meshMaterials.push_back({TreeModel::DeadLeavesMaterial, MaterialModel{}});
            const auto* const kept = objects[2].get();
            compiler.apply(model);
            Assert::IsTrue(objects[2].get() == kept, L"in place", LINE_INFO());

            model.objects[0].storm = StormModel{};
            bushes.dead = Zero<Float>();
            compiler.apply(model);
            const auto after = places();
            Assert::AreEqual(before.size(), after.size(), L"all of them", LINE_INFO());
            for (auto index = Zero<ASizeT>(); index < before.size(); ++index)
            {
                Assert::IsTrue(allTrue(before[index] == after[index]), L"stand again", LINE_INFO());
            }
            Assert::AreEqual(ASizeT{2}, resources.counts().trees, L"the others' meshes are gone", LINE_INFO());
            Assert::IsTrue(compiler.objectInfo(0).meshMaterials.empty(), L"and the pits", LINE_INFO());
            Assert::IsTrue(objects[0]->getOperandMaterials().empty(), L"with their earth", LINE_INFO());
        }

        // A tree of its own in a storm falls on its landscape: along the slope, beside others, with a pit where it
        // stood; and stands again after it
        TEST_METHOD(aTreeOfItsOwnFallsOnTheLandscape)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = settledScene();
            model.objects[0].form.landscape.clearings.clear();
            auto& tree = model.objects.emplace_back();
            tree.name = "tree";
            tree.form = treePreset(TreePreset::Conifer).form;
            tree.form.tree.height = One<Float>();
            tree.form.tree.trunkRadius = static_cast<Float>(0.02);
            tree.form.tree.branches[0].count = 12;
            tree.form.tree.branches[1].count = 4;
            tree.placement.anchor = Anchor::Ground;
            tree.placement.translation = Float3(One<Float>(), Zero<Float>(), One<Float>());
            compiler.apply(model);
            const auto& objects = scene.getSceneObjects();
            const auto treeInfo = [&] { return *compiler.objectInfo(2).tree; };
            const auto foot = [&]
            {
                const auto& at = model.objects[2].placement.translation;
                return heightAt(*objects[0], x(at), z(at));
            };
            Assert::IsTrue(treeInfo().fall == raytracer::TreeFall::Standing, L"it stands", LINE_INFO());
            const auto whole = foot();
            const auto* const former = objects[2].get();

            tree.form.tree.condition.storm = {
                .speed = static_cast<Float>(60), .direction = static_cast<Float>(270), .yearsAgo = One<Float>()
            };
            tree.form.tree.condition.anchorage = One<Float>();
            compiler.apply(model);
            Assert::IsTrue(objects[2].get() == former, L"in place", LINE_INFO());
            Assert::IsTrue(treeInfo().fall == raytracer::TreeFall::Uprooted && !treeInfo().held, L"it fell",
                           LINE_INFO());
            const auto pit = foot();
            Assert::IsTrue(pit < whole - static_cast<Float>(0.02), L"a pit", LINE_INFO());
            Assert::AreEqual(
                whole, y(objects[2]->getTransform().translation), static_cast<Float>(1e-4), L"on the ground around it",
                LINE_INFO()
            );
            Assert::AreEqual(ASizeT{1}, compiler.objectInfo(0).meshMaterials.size(), L"earth", LINE_INFO());
            // it lies within its length above the ground under its middle
            const auto bounds = worldBounds(*objects[2]);
            const auto middle = Half<Float4>() * (bounds.minimum + bounds.maximum);
            Assert::IsTrue(x(bounds.maximum) - x(bounds.minimum) > static_cast<Float>(0.7), L"it lies", LINE_INFO());
            Assert::AreEqual(
                heightAt(*objects[0], x(middle), z(middle)), y(middle), static_cast<Float>(0.25), L"on the slope",
                LINE_INFO()
            );
            // nothing changes with nothing, and it is as built anew
            const auto* const ground = objects[0]->getForm();
            const auto* const lying = objects[2]->getForm();
            model.camera.position += OneY<Float3>();
            compiler.apply(model);
            Assert::IsTrue(objects[0]->getForm() == ground && objects[2]->getForm() == lying, L"kept", LINE_INFO());
            auto otherScene = makeScene();
            SceneCompiler other{otherScene, resources};
            other.apply(model);
            Assert::IsTrue(
                allTrue(other.objectInfo(2).boundsMin == compiler.objectInfo(2).boundsMin)
                && other.objectInfo(0).faces == compiler.objectInfo(0).faces, L"the same", LINE_INFO()
            );

            // moss on it goes with the years, in place
            const auto* const diffusion = objects[2]->getDiffusionShader();
            tree.form.tree.condition.mossYears = Two<Float>();
            compiler.apply(model);
            Assert::IsTrue(objects[2]->getForm() == lying, L"the same tree", LINE_INFO());
            Assert::IsTrue(objects[2]->getDiffusionShader() != diffusion, L"with more moss", LINE_INFO());

            // moved, its pit goes with it
            tree.placement.translation = Float3(-One<Float>(), Zero<Float>(), Half<Float>());
            compiler.apply(model);
            Assert::AreEqual(whole, heightAt(*objects[0], One<Float>(), One<Float>()), static_cast<Float>(1e-4),
                             L"closed again", LINE_INFO());
            Assert::IsTrue(foot() < y(objects[2]->getTransform().translation) - static_cast<Float>(0.02),
                           L"another pit", LINE_INFO());

            // trees all around hold it
            auto thicket = tree;
            thicket.form.tree.condition = {};
            for (auto post = 0; post < 40; ++post)
            {
                thicket.name = "post " + std::to_string(post);
                thicket.placement.translation = Float3(
                    static_cast<Float>(-0.4), Zero<Float>(),
                    static_cast<Float>(0.05) * static_cast<Float>(post) - Half<Float>()
                );
                model.objects.push_back(thicket);
            }
            compiler.apply(model);
            Assert::IsTrue(treeInfo().fall == raytracer::TreeFall::Standing && treeInfo().held, L"held", LINE_INFO());
            Assert::IsTrue(compiler.objectInfo(0).meshMaterials.empty(), L"no pit", LINE_INFO());

            // after the storm it stands as before
            model.objects.resize(3);
            model.objects[2].form.tree.condition.storm = {};
            compiler.apply(model);
            Assert::IsTrue(treeInfo().fall == raytracer::TreeFall::Standing && !treeInfo().held, L"it stands",
                           LINE_INFO());
        }

        TEST_METHOD(plantsAreAnyFiniteForm)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = plantedScene();
            model.objects[0].plants[0].plant.form = FormModel::of(FormKind::Plane);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{}, compiler.objectInfo(0).landscape->plants[0].count, L"no planes", LINE_INFO());
            Assert::IsTrue(compiler.objectInfo(0).landscape->plants[1].count > Zero<ASizeT>(), L"but stones",
                           LINE_INFO());
            auto pair = FormModel::of(FormKind::CSG);
            pair.operation = raytracer::CSGOperation::Union;
            model.objects[0].plants[0].plant.form = pair;
            compiler.apply(model);
            Assert::IsTrue(compiler.objectInfo(0).landscape->plants[0].count > Zero<ASizeT>(), L"CSG forms",
                           LINE_INFO());
            const auto& bounds = worldBounds(*scene.getSceneObjects()[2]);
            const auto& at = scene.getSceneObjects()[2]->getTransform().translation;
            Assert::AreEqual(
                heightAt(*scene.getSceneObjects()[0], x(at), z(at)), y(bounds.minimum), static_cast<Float>(1e-4),
                L"by their bottom", LINE_INFO()
            );
        }

        TEST_METHOD(sceneGraphFollowsMovedObjectsAndLights)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            // below the ball
            model.objects[0].placement.translation = Float3(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>());
            compiler.apply(model);
            // what a ray from 5 above the point down meets
            const auto below = [&](const Float px, const Float pz) -> const raytracer::ObjectGeometry*
            {
                raytracer::SceneIntersection hit;
                const primitives::RayCast rayCast{
                    primitives::Ray{
                        Float4(px, static_cast<Float>(5), pz, One<Float>()),
                        Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())
                    },
                    primitives::cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)
                };
                return scene.findNearestIntersection(rayCast, nullptr, hit) < static_cast<Float>(100) ? hit.object
                                                                                                      : nullptr;
            };
            const auto* sphereLight = scene.getSceneObjects()[0].get();
            const auto* floor = scene.getSceneObjects()[2].get();
            const auto* ball = scene.getSceneObjects()[3].get();
            Assert::IsTrue(below(static_cast<Float>(0.1), static_cast<Float>(0.1)) == ball, L"the ball", LINE_INFO());
            Assert::IsTrue(
                below(static_cast<Float>(1.01), static_cast<Float>(1.01)) == sphereLight, L"the sphere light",
                LINE_INFO()
            );

            model.objects[1].placement.translation =
                Float3(static_cast<Float>(7), NegativeOne<Float>(), static_cast<Float>(-8));
            model.lights[1].position = Float3(static_cast<Float>(-6), One<Float>(), static_cast<Float>(3));
            compiler.apply(model);
            Assert::IsTrue(
                below(static_cast<Float>(7.1), static_cast<Float>(-8.1)) == ball, L"the ball where it went", LINE_INFO()
            );
            Assert::IsTrue(
                below(static_cast<Float>(-6.01), static_cast<Float>(3.01)) == sphereLight, L"the light where it went",
                LINE_INFO()
            );
            Assert::IsTrue(
                below(static_cast<Float>(0.1), static_cast<Float>(0.1)) == floor, L"where the ball was", LINE_INFO()
            );
            Assert::IsTrue(
                below(static_cast<Float>(1.01), static_cast<Float>(1.01)) == floor, L"where the light was", LINE_INFO()
            );

            // an infinite object isn't in the graph
            model.objects[0].placement.translation = Float3(Zero<Float>(), static_cast<Float>(3), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(
                below(static_cast<Float>(7.1), static_cast<Float>(-8.1)) == floor, L"the floor above the ball",
                LINE_INFO()
            );
        }

        TEST_METHOD(noiseShadersKeepTheirGeneratorsWhileSeedsChange)
        {
            // a generator goes with the last shader that samples it: another object's seed, changed again and again,
            // leaves an object's noise as it was, and a seed that comes back gives its noise again
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            for (auto& object : model.objects)
            {
                object.material.channelOverride(MaterialChannel::Diffusion) =
                    ChannelModel::noiseOf(NoiseKind::Perlin, 1);
            }
            compiler.apply(model);
            const auto* floor = scene.getSceneObjects()[2].get();
            const auto* ball = scene.getSceneObjects()[3].get();
            raytracer::FacetIntersection hit{};
            hit.texCoords =
                Float4{static_cast<Float>(0.3), static_cast<Float>(0.7), static_cast<Float>(0.2), One<Float>()};
            const auto noiseOn = [&hit](const raytracer::SceneObject* object)
            {
                return x(object->getDiffusionShader()->sample(*object, hit));
            };
            const auto shared = noiseOn(floor);
            Assert::AreEqual(shared, noiseOn(ball), Zero<Float>(), L"one seed, one noise", LINE_INFO());

            const auto startSeed = model.objects[1].material.channelOverride(MaterialChannel::Diffusion)->seed;
            auto differed = false;
            for (auto step = 1; step <= 8; ++step)
            {
                model.objects[1].material.channelOverride(MaterialChannel::Diffusion)->seed = startSeed + step;
                compiler.apply(model);
                Assert::AreEqual(shared, noiseOn(floor), Zero<Float>(), L"the floor's noise stays", LINE_INFO());
                differed = differed || noiseOn(ball) != shared;
            }
            Assert::IsTrue(differed, L"other seeds, other noise", LINE_INFO());

            model.objects[1].material.channelOverride(MaterialChannel::Diffusion)->seed = startSeed;
            compiler.apply(model);
            Assert::AreEqual(shared, noiseOn(ball), Zero<Float>(), L"the first seed's noise again", LINE_INFO());
        }

        TEST_METHOD(changesMaterialsAndTextureTransformsInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            model.objects[1].material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product({
                ChannelModel::noiseOf(NoiseKind::Perlin, 2), ChannelModel::noiseOf(NoiseKind::Simplex, 2)
            });
            compiler.apply(model);
            const auto* ball = scene.getSceneObjects()[3].get();

            // another product, then the type's colour: each replaces the shaders sampling the former inner ones
            model.objects[1].material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product({
                ChannelModel::noiseOf(NoiseKind::Simplex, 3), ChannelModel::normals(),
                ChannelModel::constant(Color::grey(Half<Float>()))
            });
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"the same object", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const raytracer::Resources::MultiplyByConstMaterialShader*>(
                ball->getDiffusionShader()), L"the new product", LINE_INFO());

            model.objects[1].material.channelOverride(MaterialChannel::Diffusion).reset();
            model.objects[1].material.type = MaterialType::Metal;
            model.objects[1].material.color = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            model.objects[1].material.ior = OneHalf<Float>();
            model.objects[1].textureTransform.scale = Two<Float2>();
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"still the same object", LINE_INFO());
            const auto* specular = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getSpecularShader());
            Assert::IsNotNull(specular, L"metal F0", LINE_INFO());
            Assert::AreEqual(
                Half<Float>(), y(specular->getConstant()), static_cast<Float>(1e-6), L"its colour", LINE_INFO()
            );
            const auto* diffusion = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getDiffusionShader());
            Assert::AreEqual(Zero<Float>(), x(diffusion->getConstant()), L"metals don't diffuse", LINE_INFO());
            const auto* eta = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getRefractionEtaShader());
            Assert::AreEqual(
                x(raytracer::RefractionIndices::refractionEta(raytracer::RefractionIndices::Vacuum, OneHalf<Float>())),
                x(eta->getConstant()), L"the ior", LINE_INFO()
            );
        }

        TEST_METHOD(compilesOperandMaterialsAndChangesThemInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel deathStar;
            deathStar.name = "death star";
            deathStar.form = FormModel::of(FormKind::CSG);
            auto& crater = deathStar.form.operands[1];
            crater.material = MaterialModel{};
            crater.material->type = MaterialType::Metal;
            crater.material->color = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            model.objects.push_back(deathStar);
            compiler.apply(model);
            const auto* object = scene.getSceneObjects()[0].get();
            Assert::AreEqual(One<ASizeT>(), object->getOperandMaterials().size(), L"the crater's", LINE_INFO());
            const auto craterSpecular = [&]
            {
                const auto* specular = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                    object->getOperandMaterials().front().specular.get());
                Assert::IsNotNull(specular, L"metal F0", LINE_INFO());
                return y(specular->getConstant());
            };
            Assert::AreEqual(Half<Float>(), craterSpecular(), static_cast<Float>(1e-6), L"its colour", LINE_INFO());
            const auto craterFloor = Float4(static_cast<Float>(0.7), static_cast<Float>(0.3), static_cast<Float>(3),
                                            One<Float>());
            raytracer::FacetIntersection hit;
            Assert::IsTrue(hitDistance(*object, craterFloor, -OneZ<Float4>(), hit) < static_cast<Float>(100),
                           L"the crater", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), hit.material, L"in the crater's material", LINE_INFO());

            model.objects[0].form.operands[1].material->color =
                Color::linearSRGB(One<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.25));
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == object, L"the same object", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), craterSpecular(), static_cast<Float>(1e-6), L"another colour",
                             LINE_INFO());

            // without a material of its own, the crater's surface is the object's
            model.objects[0].form.operands[1].material.reset();
            compiler.apply(model);
            object = scene.getSceneObjects()[0].get();
            Assert::IsTrue(object->getOperandMaterials().empty(), L"none", LINE_INFO());
            Assert::IsTrue(hitDistance(*object, craterFloor, -OneZ<Float4>(), hit) < static_cast<Float>(100),
                           L"still the crater", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), hit.material, L"in the object's material", LINE_INFO());
        }

        TEST_METHOD(objMeshesTakeTheirFilesMaterialsAndTheirReplacements)
        {
            // a working directory with meshes/, as the app's data/: a square of two facets, each of a material
            const auto previous = std::filesystem::current_path();
            const auto directory = std::filesystem::temp_directory_path() / "scenemodel_obj_materials_test";
            std::filesystem::create_directories(directory / "meshes");
            std::filesystem::current_path(directory);
            {
                std::ofstream obj{"meshes/pair.obj"};
                obj << "mtllib pair.mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n"
                       "usemtl lower\nf 1 2 3\nusemtl upper\nf 1 3 4\n";
                std::ofstream mtl{"meshes/pair.mtl"};
                mtl << "newmtl lower\nKd 1 0.5 0.25\nKs 0.5 0.5 0.5\nPm 1\nnewmtl upper\nKd 0.25 0.5 1\n";
            }
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel pair;
            pair.name = "pair";
            pair.form = FormModel::of(FormKind::Mesh);
            pair.form.mesh = "pair.obj";
            pair.form.fit = Two<Float>();
            model.objects.push_back(pair);
            compiler.apply(model);
            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);

            const auto* object = scene.getSceneObjects()[0].get();
            Assert::AreEqual(Two<ASizeT>(), object->getOperandMaterials().size(), L"the file's two", LINE_INFO());
            const auto constantOf = [](const std::unique_ptr<const raytracer::ObjectShader::MaterialShader>& channel)
            {
                const auto* constant = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(channel.get());
                Assert::IsNotNull(constant, L"a constant", LINE_INFO());
                return constant->getConstant();
            };
            Assert::AreEqual(
                Half<Float>(), y(constantOf(object->getOperandMaterials()[0].specular)), static_cast<Float>(1e-6),
                L"the first: a metal of its colour", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), z(constantOf(object->getOperandMaterials()[1].diffusion)), static_cast<Float>(1e-6),
                L"the second: matte in its colour", LINE_INFO()
            );
            // the square is 2 across, around the origin, facing +z
            raytracer::FacetIntersection hit;
            const auto from = [](const double x, const double y)
            {
                return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(3), One<Float>());
            };
            Assert::IsTrue(
                hitDistance(*object, from(0.5, -0.5), -OneZ<Float4>(), hit) < static_cast<Float>(100), L"the lower",
                LINE_INFO()
            );
            Assert::AreEqual(One<UInt_32>(), hit.material, L"in the file's first material", LINE_INFO());
            Assert::IsTrue(
                hitDistance(*object, from(-0.5, 0.5), -OneZ<Float4>(), hit) < static_cast<Float>(100), L"the upper",
                LINE_INFO()
            );
            Assert::AreEqual(Two<UInt_32>(), hit.material, L"in the file's second material", LINE_INFO());

            const auto info = compiler.objectInfo(0);
            Assert::AreEqual(Two<ASizeT>(), info.meshMaterials.size(), L"published by their names", LINE_INFO());
            Assert::AreEqual(std::string("lower"), info.meshMaterials[0].name, L"the first", LINE_INFO());
            Assert::IsTrue(info.meshMaterials[0].material.type == MaterialType::Metal, L"as the file", LINE_INFO());
            Assert::IsTrue(info.meshMaterials[1].material.type == MaterialType::Matte, L"as the file", LINE_INFO());

            // a replacement by name changes in place
            MaterialModel jade;
            jade.type = MaterialType::Matte;
            jade.color = Color::linearSRGB(Zero<Float>(), static_cast<Float>(0.75), Zero<Float>());
            model.objects[0].meshMaterials.push_back({"upper", jade});
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == object, L"the same object", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), object->getOperandMaterials().size(), L"still two", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.75), y(constantOf(object->getOperandMaterials()[1].diffusion)),
                static_cast<Float>(1e-6), L"the replacement", LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>(), y(constantOf(object->getOperandMaterials()[0].specular)), static_cast<Float>(1e-6),
                L"the first as it was", LINE_INFO()
            );
            Assert::IsTrue(
                compiler.objectInfo(0).meshMaterials[1].material.type == MaterialType::Matte
                    && compiler.objectInfo(0).meshMaterials[1].material != jade,
                L"published as the file describes it", LINE_INFO()
            );

            model.objects[0].meshMaterials.clear();
            compiler.apply(model);
            Assert::AreEqual(
                One<Float>(), z(constantOf(scene.getSceneObjects()[0]->getOperandMaterials()[1].diffusion)),
                static_cast<Float>(1e-6), L"the file's again", LINE_INFO()
            );
        }

        TEST_METHOD(textureChannelsOfOneImageChannelSampleItAsGrey)
        {
            // a working directory with textures/, as the app's data/: one texel of the red 51, green 102, blue 204
            const auto previous = std::filesystem::current_path();
            const auto directory = std::filesystem::temp_directory_path() / "scenemodel_image_channel_test";
            std::filesystem::create_directories(directory / "textures");
            std::filesystem::current_path(directory);
            {
                std::ofstream ppm{"textures/packed.ppm", std::ios::binary | std::ios::trunc};
                ppm << "P6\n1 1\n255\n";
                const unsigned char texel[]{51, 102, 204};
                ppm.write(reinterpret_cast<const char*>(texel), sizeof(texel));
            }
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            const auto sphereOf = [](const raytracer::ImageChannel imageChannel)
            {
                ObjectModel sphere;
                sphere.form.kind = FormKind::Sphere;
                sphere.material.type = MaterialType::Plastic;
                auto packed = ChannelModel::image("packed");
                packed.linear = true;
                packed.imageChannel = imageChannel;
                sphere.material.channelOverride(MaterialChannel::Roughness) = packed;
                return sphere;
            };
            model.objects.push_back(sphereOf(raytracer::ImageChannel::Red));
            model.objects.push_back(sphereOf(raytracer::ImageChannel::Green));
            model.objects.push_back(sphereOf(raytracer::ImageChannel::Blue));
            model.objects.push_back(sphereOf(raytracer::ImageChannel::All));
            compiler.apply(model);

            const auto tolerance = static_cast<Float>(1e-6);
            const auto roughnessOf = [&](const ASizeT index)
            {
                const auto* const object = scene.getSceneObjects()[index].get();
                raytracer::FacetIntersection hit{};
                hit.texCoords = Half<Float4>();
                return object->getRoughnessShader()->sample(*object, hit);
            };
            const auto assertChannel = [&](const ASizeT index, const double byte, const wchar_t* const what)
            {
                const auto* const shader = scene.getSceneObjects()[index]->getRoughnessShader();
                Assert::IsNotNull(dynamic_cast<const raytracer::HDRImageChannelShader*>(shader), what, LINE_INFO());
                const auto value = roughnessOf(index);
                const auto expected = static_cast<Float>(byte / 255.0);
                Assert::AreEqual(expected, x(value), tolerance, what, LINE_INFO());
                Assert::AreEqual(expected, y(value), tolerance, L"as a grey", LINE_INFO());
                Assert::AreEqual(expected, z(value), tolerance, L"as a grey", LINE_INFO());
            };
            assertChannel(0, 51, L"the red");
            assertChannel(1, 102, L"the green");
            assertChannel(2, 204, L"the blue");
            const auto* const colour = scene.getSceneObjects()[3]->getRoughnessShader();
            Assert::IsNotNull(dynamic_cast<const raytracer::HDRImageShader*>(colour), L"the image's colour", LINE_INFO());
            Assert::IsNull(
                dynamic_cast<const raytracer::HDRImageChannelShader*>(colour), L"not one channel", LINE_INFO()
            );
            const auto whole = roughnessOf(3);
            Assert::AreEqual(static_cast<Float>(51.0 / 255.0), x(whole), tolerance, L"its red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(204.0 / 255.0), z(whole), tolerance, L"its blue", LINE_INFO());

            // another channel is an edit in place
            const auto* const object = scene.getSceneObjects()[0].get();
            model.objects[0].material.channelOverride(MaterialChannel::Roughness)->imageChannel =
                raytracer::ImageChannel::Blue;
            model.objects[3].material.channelOverride(MaterialChannel::Roughness)->imageChannel =
                raytracer::ImageChannel::Green;
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == object, L"the same object", LINE_INFO());
            assertChannel(0, 204, L"the blue now");
            assertChannel(3, 102, L"the green in place of the colour");

            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }

        TEST_METHOD(objMeshesPublishTheMapsTheyTookAndPackedRoughness)
        {
            // a working directory with meshes/ and textures/: a square of two facets, each of a material
            const auto previous = std::filesystem::current_path();
            const auto directory = std::filesystem::temp_directory_path() / "scenemodel_mesh_maps_test";
            std::filesystem::create_directories(directory / "meshes");
            std::filesystem::create_directories(directory / "textures");
            std::filesystem::current_path(directory);
            // images of 2 x 1 texels, each of one grey
            const auto writePNG = [](const std::string& name, const int left, const int right)
            {
                raytracer::Bitmap bitmap{Size2{2, 1}};
                for (ASizeT i = 0; i < bitmap.getStride(); ++i)
                {
                    bitmap[i] = static_cast<raytracer::Bitmap::VectorType::ValueType>(i < 3 ? left : i < 6 ? right : 0);
                }
                Assert::IsTrue(bitmap.saveAsPNG("textures/" + name), L"written", LINE_INFO());
            };
            writePNG("leaf_mask.png", 0, 255);
            writePNG("leaf_normal.png", 128, 255);
            writePNG("opaque.png", 255, 255);
            {
                std::ofstream ppm{"textures/orm.ppm", std::ios::binary | std::ios::trunc};
                ppm << "P6\n1 1\n255\n";
                const unsigned char texel[]{51, 102, 204};
                ppm.write(reinterpret_cast<const char*>(texel), sizeof(texel));
                std::ofstream obj{"meshes/twig.obj"};
                obj << "mtllib twig.mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                       "usemtl leaf\nf 1/1 2/2 3/3\nusemtl bark\nf 1/1 3/3 4/4\n";
                std::ofstream mtl{"meshes/twig.mtl"};
                mtl << "newmtl bark\nKd 0.5 0.25 0.125\nmap_d opaque.png\nnorm no_such_normals.png\n"
                       "newmtl leaf\nKd 0 1 0\nKs 0.5 0.5 0.5\nmap_d maps\\leaf_mask.png\n"
                       "norm -bm 0.5 maps/leaf_normal.png\nmap_Pr -imfchan g orm.ppm\n";
            }
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel twig;
            twig.name = "twig";
            twig.form = FormModel::of(FormKind::Mesh);
            twig.form.mesh = "twig.obj";
            twig.form.fit = Two<Float>();
            model.objects.push_back(twig);
            ObjectModel ball;
            ball.form.kind = FormKind::Sphere;
            model.objects.push_back(ball);
            compiler.apply(model);

            const auto assertMaps = [&](const wchar_t* const what)
            {
                const auto info = compiler.objectInfo(0);
                Assert::AreEqual(Two<ASizeT>(), info.meshMaterials.size(), what, LINE_INFO());
                Assert::AreEqual(Two<ASizeT>(), info.meshMaps.size(), L"one per file material", LINE_INFO());
                Assert::AreEqual(std::string("leaf"), info.meshMaterials[0].name, L"the first", LINE_INFO());
                Assert::AreEqual(
                    std::string("leaf_mask.png"), info.meshMaps[0].cutout, L"its cutout, by the image's name",
                    LINE_INFO()
                );
                Assert::AreEqual(
                    std::string("leaf_normal.png"), info.meshMaps[0].normalMap, L"its normal map", LINE_INFO()
                );
                Assert::IsTrue(info.meshMaps[1].cutout.empty(), L"an opaque image is no cutout", LINE_INFO());
                Assert::IsTrue(info.meshMaps[1].normalMap.empty(), L"a missing image no normal map", LINE_INFO());
            };
            assertMaps(L"the file's two");
            Assert::IsTrue(compiler.objectInfo(1).meshMaps.empty(), L"none of a form", LINE_INFO());
            Assert::IsTrue(compiler.objectInfo(1).meshMaterials.empty(), L"none of a form", LINE_INFO());

            // the roughness of the file's first material: the green of its image
            const auto* object = scene.getSceneObjects()[0].get();
            Assert::AreEqual(Two<ASizeT>(), object->getOperandMaterials().size(), L"the file's two", LINE_INFO());
            const auto roughness = compiler.objectInfo(0).meshMaterials[0].material.channelOverride(
                MaterialChannel::Roughness
            );
            Assert::IsTrue(
                roughness.has_value() && roughness->imageChannel == raytracer::ImageChannel::Green,
                L"published with its channel", LINE_INFO()
            );
            const auto* const shader = object->getOperandMaterials()[0].roughness.get();
            Assert::IsNotNull(
                dynamic_cast<const raytracer::HDRImageChannelShader*>(shader), L"one channel of the image",
                LINE_INFO()
            );
            raytracer::FacetIntersection sampled{};
            sampled.texCoords = Half<Float4>();
            Assert::AreEqual(
                static_cast<Float>(102.0 / 255.0), x(shader->sample(*object, sampled)), static_cast<Float>(1e-6),
                L"the green", LINE_INFO()
            );

            // the square is 2 across, around the origin, facing +z: the leaf is its lower right facet, cut out where
            // u is below a half (x below 0)
            raytracer::FacetIntersection hit;
            const auto from = [](const double x, const double y)
            {
                return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(3), One<Float>());
            };
            Assert::IsTrue(
                hitDistance(*object, from(0.5, -0.25), -OneZ<Float4>(), hit) < static_cast<Float>(100),
                L"the leaf where its mask is white", LINE_INFO()
            );
            Assert::AreEqual(One<UInt_32>(), hit.material, L"in the file's first material", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(100), hitDistance(*object, from(-0.25, -0.75), -OneZ<Float4>(), hit),
                static_cast<Float>(1e-3), L"through the leaf where its mask is black", LINE_INFO()
            );
            Assert::IsTrue(
                hitDistance(*object, from(-0.75, -0.25), -OneZ<Float4>(), hit) < static_cast<Float>(100),
                L"the bark, whole", LINE_INFO()
            );
            Assert::AreEqual(Two<UInt_32>(), hit.material, L"in the file's second material", LINE_INFO());

            // a material that replaces the file's leaves the maps with the mesh
            MaterialModel gold;
            gold.type = MaterialType::Metal;
            model.objects[0].meshMaterials.push_back({"leaf", gold});
            compiler.apply(model);
            assertMaps(L"still the file's two");
            object = scene.getSceneObjects()[0].get();
            Assert::AreEqual(
                static_cast<Float>(100), hitDistance(*object, from(-0.25, -0.75), -OneZ<Float4>(), hit),
                static_cast<Float>(1e-3), L"still cut out", LINE_INFO()
            );

            std::filesystem::current_path(previous);
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }

        TEST_METHOD(rebuildsWhereTheStructureChanged)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);

            model.lights[0].type = LightType::Sphere;
            model.objects.pop_back();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{4}, scene.getSceneObjects().size(), L"three emitters and the floor", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, compiler.objectInfos().size(), L"one object", LINE_INFO());

            model.lights.clear();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{0}, scene.getLights().size(), L"no lights", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.getSceneObjects().size(), L"the floor", LINE_INFO());
        }

        TEST_METHOD(missingFilesLeaveObjectsOutOrSampleGrey)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel mesh;
            mesh.name = "missing mesh";
            mesh.form.kind = FormKind::Mesh;
            mesh.form.mesh = "no_such_mesh";
            mesh.form.fit = One<Float>();
            model.objects.push_back(mesh);
            ObjectModel textured;
            textured.form.kind = FormKind::Sphere;
            textured.material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::image("no_such_texture");
            model.objects.push_back(textured);
            compiler.apply(model);

            const auto infos = compiler.objectInfos();
            Assert::IsFalse(infos[0].compiled, L"left out", LINE_INFO());
            Assert::IsTrue(infos[1].compiled, L"kept", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.getSceneObjects().size(), L"one object", LINE_INFO());
            const auto* diffusion = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                scene.getSceneObjects()[0]->getDiffusionShader());
            Assert::IsNotNull(diffusion, L"grey instead", LINE_INFO());
            Assert::AreEqual(Half<Float>(), x(diffusion->getConstant()), L"grey", LINE_INFO());

            // moving the object that isn't there changes nothing
            model.objects[0].placement.translation[0] = One<Float>();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getSceneObjects().size(), L"still one object", LINE_INFO());
        }

        TEST_METHOD(rectangleLightsGlowFromAThinBox)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel panel;
            panel.type = LightType::Box;
            panel.size = Float3(One<Float>(), Zero<Float>(), One<Float>());
            model.lights.push_back(panel);
            compiler.apply(model);
            const auto bounds = static_cast<const raytracer::GeometryNode&>(*scene.getSceneObjects()[0])
                .includeInBounding(primitives::AxisAlignedBoundingBox{});
            Assert::IsTrue(std::isfinite(y(bounds.maximum)) && y(bounds.maximum) > Zero<Float>(), L"a finite thin box",
                           LINE_INFO());
        }

        TEST_METHOD(subsurfaceMaterialsCompileTheirScatteringLengths)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel object;
            object.form.kind = FormKind::Box;
            object.material.type = MaterialType::Subsurface;
            // the mean free paths: the distance times the tint
            object.material.scatteringDistance = static_cast<Float>(0.4);
            object.material.scatteringTint = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            model.objects.push_back(object);
            compiler.apply(model);

            const auto* subsurface = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                scene.getSceneObjects()[0]->getSubsurfaceShader());
            Assert::IsNotNull(subsurface, L"the scattering lengths", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), x(subsurface->getConstant()), L"red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.2), y(subsurface->getConstant()), static_cast<Float>(1e-6),
                             L"green", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), z(subsurface->getConstant()), static_cast<Float>(1e-6), L"blue",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), w(subsurface->getConstant()), L"no w", LINE_INFO());

            // in place: no distance scatters nothing
            model.objects[0].material.scatteringDistance = Zero<Float>();
            compiler.apply(model);
            subsurface = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                scene.getSceneObjects()[0]->getSubsurfaceShader());
            Assert::IsNotNull(subsurface, L"still the type's channel", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x(subsurface->getConstant()), L"no lengths", LINE_INFO());

            // in place: another type has none
            model.objects[0].material.type = MaterialType::Matte;
            compiler.apply(model);
            Assert::IsNull(scene.getSceneObjects()[0]->getSubsurfaceShader(), L"matte", LINE_INFO());
        }

        // The transmittance: the absorption lengths that bring white light to the colour after the distance, and the
        // distance in w (the raytracer upsamples the colour there); an override's lengths come without
        TEST_METHOD(dielectricsCompileTheirAbsorptionWithItsDistance)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel object;
            object.form.kind = FormKind::Sphere;
            object.material.type = MaterialType::Dielectric;
            object.material.ior = OneHalf<Float>();
            model.objects.push_back(object);
            ObjectModel deathStar;
            deathStar.form = FormModel::of(FormKind::CSG);
            deathStar.form.operands[1].material = object.material;
            deathStar.form.operands[1].material->absorptionColor = Color::grey(Half<Float>());
            deathStar.form.operands[1].material->absorptionDistance = static_cast<Float>(4);
            model.objects.push_back(deathStar);
            compiler.apply(model);
            const auto& compiled = *scene.getSceneObjects()[0];
            const auto transmittance = [&]
            {
                const auto* shader = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                    compiled.getTransmittanceShader());
                Assert::IsNotNull(shader, L"a constant", LINE_INFO());
                return shader->getConstant();
            };
            // white: clear
            Assert::IsTrue(x(transmittance()) > static_cast<Float>(1e5), L"clear red", LINE_INFO());
            Assert::IsTrue(z(transmittance()) > static_cast<Float>(1e5), L"clear blue", LINE_INFO());
            Assert::AreEqual(One<Float>(), w(transmittance()), L"the default distance", LINE_INFO());

            // in place: a colour at a distance
            model.objects[0].material.absorptionColor =
                Color::linearSRGB(Half<Float>(), static_cast<Float>(0.25), One<Float>());
            model.objects[0].material.absorptionDistance = Two<Float>();
            compiler.apply(model);
            Assert::AreEqual(static_cast<Float>(2.0 / std::log(2.0)), x(transmittance()), static_cast<Float>(1e-4),
                             L"half after 2", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.0 / std::log(2.0)), y(transmittance()), static_cast<Float>(1e-4),
                             L"a quarter after 2", LINE_INFO());
            Assert::IsTrue(z(transmittance()) > static_cast<Float>(2e5), L"blue passes", LINE_INFO());
            Assert::AreEqual(Two<Float>(), w(transmittance()), L"the distance", LINE_INFO());

            // an operand's material has it too
            const auto* crater = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                scene.getSceneObjects()[1]->getOperandMaterials().front().transmittance.get());
            Assert::IsNotNull(crater, L"the crater's transmittance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(4.0 / std::log(2.0)), y(crater->getConstant()),
                             static_cast<Float>(1e-4), L"its lengths", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(4), w(crater->getConstant()), L"its distance", LINE_INFO());

            // an override gives plain lengths
            model.objects[0].material.channelOverride(MaterialChannel::Transmittance) =
                ChannelModel::constant(Color::grey(static_cast<Float>(0.7)));
            compiler.apply(model);
            Assert::AreEqual(static_cast<Float>(0.7), x(transmittance()), L"the override's length", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), w(transmittance()), L"no distance", LINE_INFO());

            // another type is opaque
            model.objects[0].material.channelOverride(MaterialChannel::Transmittance).reset();
            model.objects[0].material.type = MaterialType::Plastic;
            compiler.apply(model);
            Assert::AreEqual(Zero<Float>(), x(transmittance()), L"opaque", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), w(transmittance()), L"opaque: no distance", LINE_INFO());
        }

        TEST_METHOD(scatteringMaterialsCompileTheirMethodAndAnisotropy)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.objects.push_back(jadeBox("jade", Zero<Float>()));
            compiler.apply(model);
            const auto& compiled = *scene.getSceneObjects()[0];
            Assert::IsTrue(compiled.getSubsurfaceMethod() == raytracer::SubsurfaceMethod::Profile, L"the profile",
                           LINE_INFO());
            Assert::AreEqual(Zero<Float>(), compiled.getSubsurfaceAnisotropy(), L"isotropic", LINE_INFO());
            Assert::IsNull(compiled.getTranslucencyShader(), L"not thin", LINE_INFO());

            // in place
            model.objects[0].material.subsurfaceMethod = ScatteringMethod::RandomWalk;
            model.objects[0].material.anisotropy = static_cast<Float>(-0.5);
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[0].get() == &compiled, L"the same object", LINE_INFO());
            Assert::IsTrue(compiled.getSubsurfaceMethod() == raytracer::SubsurfaceMethod::RandomWalk,
                           L"the random walk", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-0.5), compiled.getSubsurfaceAnisotropy(), L"backwards", LINE_INFO());

            // a model built in code stays within the walk's range
            model.objects[0].material.anisotropy = Two<Float>();
            compiler.apply(model);
            Assert::AreEqual(MaterialModel::MaxAnisotropy, compiled.getSubsurfaceAnisotropy(), L"clamped", LINE_INFO());
        }

        TEST_METHOD(milkGlassDiffusesAndScatters)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel object;
            object.form.kind = FormKind::Sphere;
            object.material.type = MaterialType::Dielectric;
            object.material.ior = OneHalf<Float>();
            object.material.color = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            object.material.scatteringDistance = static_cast<Float>(0.3);
            model.objects.push_back(object);
            compiler.apply(model);
            const auto& compiled = *scene.getSceneObjects()[0];
            const auto diffusion = [&]
            {
                const auto* shader = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                    compiled.getDiffusionShader());
                Assert::IsNotNull(shader, L"a constant", LINE_INFO());
                return shader->getConstant();
            };
            Assert::AreEqual(Zero<Float>(), x(diffusion()), L"clear glass doesn't diffuse", LINE_INFO());
            Assert::IsNull(compiled.getSubsurfaceShader(), L"nor scatter", LINE_INFO());

            model.objects[0].material.cloudiness = Half<Float>();
            model.objects[0].material.subsurfaceMethod = ScatteringMethod::RandomWalk;
            model.objects[0].material.anisotropy = static_cast<Float>(0.8);
            compiler.apply(model);
            Assert::AreEqual(Half<Float>(), x(diffusion()), static_cast<Float>(1e-6), L"red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.125), z(diffusion()), static_cast<Float>(1e-6), L"blue",
                             LINE_INFO());
            const auto* subsurface = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getSubsurfaceShader());
            Assert::IsNotNull(subsurface, L"the scattering lengths", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), y(subsurface->getConstant()), L"green", LINE_INFO());
            Assert::IsTrue(compiled.getSubsurfaceMethod() == raytracer::SubsurfaceMethod::RandomWalk,
                           L"the random walk", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.8), compiled.getSubsurfaceAnisotropy(), L"forwards", LINE_INFO());
            const auto* transmittance = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getTransmittanceShader());
            Assert::IsTrue(x(transmittance->getConstant()) > static_cast<Float>(1e5), L"still transmissive",
                           LINE_INFO());
        }

        TEST_METHOD(plasticsCompileTheirMetalness)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel sphere;
            sphere.form.kind = FormKind::Sphere;
            sphere.material.type = MaterialType::Plastic;
            model.objects.push_back(sphere);
            compiler.apply(model);
            const auto& compiled = *scene.getSceneObjects()[0];
            Assert::IsNull(compiled.getMetalnessShader(), L"plastic alone: no channel", LINE_INFO());

            model.objects[0].material.metalness = static_cast<Float>(0.4);
            compiler.apply(model);
            const auto* metalness = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getMetalnessShader());
            Assert::IsNotNull(metalness, L"partly metal", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), x(metalness->getConstant()), L"its share", LINE_INFO());

            model.objects[0].material.channelOverride(MaterialChannel::Metalness) = ChannelModel::normals();
            compiler.apply(model);
            Assert::IsNotNull(
                dynamic_cast<const raytracer::IntersectionNormalShader*>(compiled.getMetalnessShader()),
                L"the override", LINE_INFO()
            );
            model.objects[0].material.type = MaterialType::Matte;
            compiler.apply(model);
            Assert::IsNull(compiled.getMetalnessShader(), L"no plastic", LINE_INFO());
        }

        TEST_METHOD(aLeafGivesBackWhatItReflectsAndLetsThroughWhatItTransmits)
        {
            // each measured leaf: lit from one side, its near side sends back R of the light and its far side T
            // (applyBRDF: the diffusion times 1 less the translucency, and times the translucency), within a thousandth
            // of each (the share is taken from the two spectra's means: ObjectShader::Material's translucencyWhole) at
            // the 8 wavelengths of the eye's context and of a silicon camera's, which reach into the near infrared
            const auto spectra = (std::filesystem::path{SCENES_DIRECTORY}.parent_path() / "spectra").string();
            for (const auto* const kind : {"leaf-broadleaf", "leaf-light", "leaf-needle", "leaf-grass", "leaf-dry"})
            {
                const auto reflected = loadSpectrumFile(std::string(kind) + "-reflectance", spectra);
                const auto transmitted = loadSpectrumFile(std::string(kind) + "-transmittance", spectra);
                Assert::IsTrue(reflected.has_value() && transmitted.has_value(), L"the files", LINE_INFO());
                auto scene = makeScene();
                raytracer::Resources resources;
                SceneCompiler compiler{scene, resources};
                SceneModel model;
                ObjectModel leaf;
                leaf.form.kind = FormKind::Disc;
                leaf.material.type = MaterialType::Translucent;
                leaf.material.color = Color::ofSpectrum(*reflected);
                leaf.material.transmitted = Color::ofSpectrum(*transmitted);
                model.objects.push_back(leaf);
                // (matte surfaces of either spectrum: what each context makes of it)
                ObjectModel mirror;
                mirror.form.kind = FormKind::Disc;
                mirror.material.color = Color::ofSpectrum(*reflected);
                model.objects.push_back(mirror);
                mirror.material.color = Color::ofSpectrum(*transmitted);
                model.objects.push_back(mirror);
                compiler.apply(model);
                Assert::AreEqual(ASizeT{4}, scene.getColorSpectra().size(), L"the sum and what passes", LINE_INFO());

                constexpr auto Bandwidth = static_cast<Float>(12.5);
                const auto silicon = raytracer::spectral::builtInSensor(raytracer::spectral::Sensor::Silicon);
                const raytracer::SpectralContext eye{
                    static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
                };
                const raytracer::SpectralContext camera{
                    static_cast<Float>(737), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra(),
                    {}, silicon.get()
                };
                auto hit = raytracer::SceneIntersection();
                const auto& compiled = *scene.getSceneObjects()[0];
                hit.object = &compiled;
                for (const auto* const context : {&eye, &camera})
                {
                    const auto surface = compiled.shade(hit, *context);
                    const auto facet = raytracer::FacetIntersection();
                    const auto back = scene.getSceneObjects()[1]->diffusionAt(facet, *context).data;
                    const auto through = scene.getSceneObjects()[2]->diffusionAt(facet, *context).data;
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        const auto sent = surface.diffusion.data[lane];
                        const auto share = surface.translucency.data[lane];
                        const auto tolerance = [](const Float value)
                        {
                            return static_cast<Float>(0.001) * value + static_cast<Float>(1e-5);
                        };
                        Assert::AreEqual(
                            back[lane], sent * (One<Float>() - share), tolerance(back[lane]), L"the near side",
                            LINE_INFO()
                        );
                        Assert::AreEqual(through[lane], sent * share, tolerance(through[lane]), L"the far side",
                                         LINE_INFO());
                        Assert::IsTrue(sent < One<Float>(), L"less than all the light", LINE_INFO());
                    }
                }
                // (the eye's last wavelength and the camera's lie beyond the red edge: a leaf sends on most of it)
                Assert::IsTrue(
                    compiled.shade(hit, camera).diffusion.data[2] > static_cast<Float>(0.6), L"bright beyond the red",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(translucentMaterialsCompileTheirTranslucency)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel leaf;
            leaf.form.kind = FormKind::Disc;
            leaf.material.type = MaterialType::Translucent;
            leaf.material.color = Color::linearSRGB(static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(0.1));
            leaf.material.translucency = static_cast<Float>(0.75);
            model.objects.push_back(leaf);
            ObjectModel deathStar;
            deathStar.form = FormModel::of(FormKind::CSG);
            deathStar.form.operands[1].material = leaf.material;
            deathStar.form.operands[1].material->subsurfaceMethod = ScatteringMethod::RandomWalk;
            deathStar.form.operands[1].material->anisotropy = static_cast<Float>(0.25);
            model.objects.push_back(deathStar);
            compiler.apply(model);

            const auto& compiled = *scene.getSceneObjects()[0];
            const auto* translucency = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getTranslucencyShader());
            Assert::IsNotNull(translucency, L"the translucency", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), x(translucency->getConstant()), L"red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), z(translucency->getConstant()), L"a grey", LINE_INFO());
            const auto* diffusion = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getDiffusionShader());
            Assert::AreEqual(Half<Float>(), y(diffusion->getConstant()), static_cast<Float>(1e-6), L"its colour",
                             LINE_INFO());
            Assert::IsNull(compiled.getSubsurfaceShader(), L"thin: no scattering", LINE_INFO());

            // an operand's material has them too
            const auto& crater = scene.getSceneObjects()[1]->getOperandMaterials().front();
            Assert::IsNotNull(crater.translucency.get(), L"the crater's translucency", LINE_INFO());
            Assert::IsTrue(crater.subsurfaceMethod == raytracer::SubsurfaceMethod::RandomWalk, L"its method",
                           LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), crater.subsurfaceAnisotropy, L"its anisotropy", LINE_INFO());
            Assert::IsNull(scene.getSceneObjects()[1]->getTranslucencyShader(), L"the object itself has none",
                           LINE_INFO());

            // an override on another type, and in place: another type has none
            model.objects[0].material.type = MaterialType::Plastic;
            model.objects[0].material.channelOverride(MaterialChannel::Translucency) = ChannelModel::normals();
            compiler.apply(model);
            Assert::IsNotNull(dynamic_cast<const raytracer::IntersectionNormalShader*>(compiled.getTranslucencyShader()),
                              L"the override", LINE_INFO());
            model.objects[0].material.channelOverride(MaterialChannel::Translucency).reset();
            compiler.apply(model);
            Assert::IsNull(compiled.getTranslucencyShader(), L"plastic", LINE_INFO());
        }

        TEST_METHOD(touchingObjectsOfOneScatteringMaterialShareAGroup)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            // two boxes side by side, a third one apart, a fourth one touching the second in another material, a matte
            // one in the middle of the first
            model.objects.push_back(jadeBox("left", Zero<Float>()));
            model.objects.push_back(jadeBox("right", One<Float>()));
            model.objects.push_back(jadeBox("apart", static_cast<Float>(5)));
            model.objects.push_back(jadeBox("wax", Two<Float>()));
            model.objects[3].material.scatteringDistance = static_cast<Float>(0.3);
            model.objects.push_back(jadeBox("matte", Zero<Float>(), static_cast<Float>(0.25)));
            model.objects[4].material.type = MaterialType::Matte;
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            const auto* group = objects[0]->getScatteringGroup();
            Assert::IsNotNull(group, L"a group", LINE_INFO());
            Assert::IsTrue(objects[1]->getScatteringGroup() == group, L"the same one", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, group->size(), L"both", LINE_INFO());
            Assert::IsTrue(std::ranges::find(*group, static_cast<const raytracer::ObjectGeometry*>(objects[0].get()),
                                             &raytracer::ObjectShader::ScatteringMember::object)
                           != group->end(), L"the left one", LINE_INFO());
            Assert::IsTrue(std::ranges::find(*group, static_cast<const raytracer::ObjectGeometry*>(objects[1].get()),
                                             &raytracer::ObjectShader::ScatteringMember::object)
                           != group->end(), L"the right one", LINE_INFO());
            Assert::IsNull(objects[2]->getScatteringGroup(), L"apart", LINE_INFO());
            Assert::IsNull(objects[3]->getScatteringGroup(), L"another material", LINE_INFO());
            Assert::IsNull(objects[4]->getScatteringGroup(), L"matte doesn't scatter", LINE_INFO());
        }

        TEST_METHOD(aCSGOperandsScatteringMaterialSharesAGroup)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            // a jade box beside a matte death star whose crater is of that jade, and one whose crater is of another
            model.objects.push_back(jadeBox("jade", Zero<Float>()));
            auto deathStar = jadeBox("star", One<Float>());
            deathStar.form = FormModel::of(FormKind::CSG);
            deathStar.form.operands[1].material = deathStar.material;
            deathStar.material.type = MaterialType::Matte;
            model.objects.push_back(deathStar);
            auto other = deathStar;
            other.name = "other";
            other.placement.translation = Float3(NegativeOne<Float>(), Zero<Float>(), Zero<Float>());
            other.form.operands[1].material->scatteringDistance = static_cast<Float>(0.3);
            model.objects.push_back(other);
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            const auto* group = objects[0]->getScatteringGroup();
            Assert::IsNotNull(group, L"a group", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, group->size(), L"the box and the star", LINE_INFO());
            Assert::IsTrue(objects[1]->getScatteringGroup(1) == group, L"the crater's", LINE_INFO());
            // what the rays cross of each member, resolved with the group
            for (const auto& member : *group)
            {
                const auto star = member.object == static_cast<const raytracer::ObjectGeometry*>(objects[1].get());
                Assert::AreEqual(star ? UInt_32{1} : UInt_32{0}, member.material, L"the member's material",
                                 LINE_INFO());
            }
            Assert::IsNull(objects[1]->getScatteringGroup(), L"the star's own material is matte", LINE_INFO());
            Assert::IsNull(objects[2]->getScatteringGroup(1), L"another jade", LINE_INFO());

            // the crater in the star's own material: no jade there anymore
            model.objects[1].form.operands[1].material.reset();
            compiler.apply(model);
            Assert::IsNull(objects[0]->getScatteringGroup(), L"alone", LINE_INFO());
            Assert::IsNull(objects[1]->getScatteringGroup(1), L"no operand material", LINE_INFO());
        }

        TEST_METHOD(scatteringGroupsFollowTheEdits)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.objects.push_back(jadeBox("left", Zero<Float>()));
            model.objects.push_back(jadeBox("middle", One<Float>()));
            model.objects.push_back(jadeBox("right", Two<Float>()));
            compiler.apply(model);
            const auto& objects = scene.getSceneObjects();
            const auto groupSize = [&](const ASizeT index)
            {
                const auto* group = objects[index]->getScatteringGroup();
                return group ? group->size() : Zero<ASizeT>();
            };
            // the left and the right one touch the middle one, not each other
            Assert::AreEqual(ASizeT{3}, groupSize(0), L"a chain", LINE_INFO());
            Assert::IsTrue(objects[2]->getScatteringGroup() == objects[0]->getScatteringGroup(), L"one group",
                           LINE_INFO());

            // the middle one moved away, in place: the others are alone
            model.objects[1].placement.translation[1] = static_cast<Float>(4);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{0}, groupSize(0), L"left alone", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(1), L"moved apart", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(2), L"right alone", LINE_INFO());

            // the left one grown to reach the right one
            model.objects[0].placement.scale = Float3(OneHalf<Float>());
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, groupSize(0), L"scaled to touch", LINE_INFO());
            Assert::IsTrue(objects[2]->getScatteringGroup() == objects[0]->getScatteringGroup(), L"with the right one",
                           LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(1), L"the middle one still apart", LINE_INFO());

            // another material, and the same one again
            model.objects[2].material.anisotropy = Half<Float>();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{0}, groupSize(0), L"other materials", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(2), L"other materials", LINE_INFO());
            model.objects[0].material.anisotropy = Half<Float>();
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, groupSize(0), L"equal again", LINE_INFO());

            // a type that doesn't scatter
            model.objects[0].material.type = MaterialType::Plastic;
            model.objects[2].material.type = MaterialType::Plastic;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{0}, groupSize(0), L"plastic", LINE_INFO());
            model.objects[0].material.type = MaterialType::Subsurface;
            model.objects[2].material.type = MaterialType::Subsurface;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, groupSize(0), L"jade again", LINE_INFO());

            // one deleted (a rebuild): the other one's group doesn't keep it
            model.objects.erase(model.objects.begin());
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, objects.size(), L"two left", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(0), L"the middle one", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, groupSize(1), L"the right one alone", LINE_INFO());

            // a duplicate where the right one is
            model.objects.push_back(model.objects[1]);
            model.objects.back().name = "copy";
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, groupSize(1), L"with its copy", LINE_INFO());
            Assert::IsTrue(objects[2]->getScatteringGroup() == objects[1]->getScatteringGroup(), L"one group",
                           LINE_INFO());
            const auto& group = *objects[1]->getScatteringGroup();
            Assert::IsTrue(std::ranges::find(group, static_cast<const raytracer::ObjectGeometry*>(objects[2].get()),
                                             &raytracer::ObjectShader::ScatteringMember::object)
                           != group.end(), L"the objects of this build", LINE_INFO());
        }

        TEST_METHOD(compilesMaterialChannels)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel object;
            object.form.kind = FormKind::Box;
            object.material.type = MaterialType::Plastic;
            object.material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product({
                ChannelModel::noiseOf(NoiseKind::Perlin, 8), ChannelModel::noiseOf(NoiseKind::Simplex, 2),
                ChannelModel::constant(Color::grey(Half<Float>()))
            });
            object.material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            model.objects.push_back(object);
            compiler.apply(model);

            const auto& compiled = *scene.getSceneObjects()[0];
            Assert::IsNull(compiled.getSubsurfaceShader(), L"plastic doesn't scatter below its surface", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const raytracer::Resources::MultiplyByConstMaterialShader*>(
                compiled.getDiffusionShader()), L"the product", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const raytracer::IntersectionNormalShader*>(compiled.getEmittanceShader()),
                              L"normals", LINE_INFO());
            const auto* specular = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getSpecularShader());
            Assert::IsNotNull(specular, L"the type's constant", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.04), x(specular->getConstant()), static_cast<Float>(1e-6), L"plastic F0",
                LINE_INFO()
            );
        }

        // Materials of measured spectra register each table once (as a reflectance, as light), alone or in a product;
        // the scene's spectra start anew with a rebuild
        TEST_METHOD(measuredSpectraCompileOncePerTable)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            const auto table = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            });
            const auto measured = Color::ofSpectrum(table);
            SceneModel model;
            ObjectModel matte;
            matte.form.kind = FormKind::Box;
            matte.material.color = measured;
            model.objects.push_back(matte);
            model.objects.push_back(matte);
            auto tinted = matte;
            tinted.material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::product({
                ChannelModel::constant(measured), ChannelModel::constant(Color::grey(Half<Float>()))
            });
            model.objects.push_back(tinted);
            auto glowing = matte;
            glowing.material.type = MaterialType::Emissive;
            model.objects.push_back(glowing);
            compiler.apply(model);

            Assert::AreEqual(ASizeT{2}, scene.getColorSpectra().size(), L"a reflectance and a light", LINE_INFO());
            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const raytracer::SpectralContext context{
                static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
            };
            const auto means = reflectanceSpectrum(*table)->meanAt(context.wavelengths, Bandwidth);
            const auto grey = context.reflectanceFromRGB(zeroW(Half<Float4>())).data;
            const auto light = lightThrough(*table)->meanAt(context.wavelengths, Bandwidth);
            const auto& objects = scene.getSceneObjects();
            const auto hit = raytracer::FacetIntersection();
            auto glowingHit = raytracer::SceneIntersection();
            glowingHit.object = objects[3].get();
            const auto emittance = objects[3]->shade(glowingHit, context).emittance.data;
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                const auto tolerance = static_cast<Float>(1e-6);
                Assert::AreEqual(means[lane], objects[0]->diffusionAt(hit, context).data[lane], tolerance, L"alone",
                                 LINE_INFO());
                Assert::AreEqual(means[lane], objects[1]->diffusionAt(hit, context).data[lane], tolerance,
                                 L"the same table", LINE_INFO());
                Assert::AreEqual(grey[lane] * means[lane], objects[2]->diffusionAt(hit, context).data[lane],
                                 tolerance, L"times grey", LINE_INFO());
                Assert::AreEqual(light[lane], emittance[lane], tolerance * light[lane], L"D65 through it",
                                 LINE_INFO());
            }
            const auto colour = toLinearSRGB(measured);
            const auto* constant =
                dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(objects[0]->getDiffusionShader());
            Assert::IsNotNull(constant, L"a constant", LINE_INFO());
            Assert::AreEqual(x(colour), x(constant->getConstant()), static_cast<Float>(1e-5), L"of its colour",
                             LINE_INFO());
            Assert::AreEqual(Half<Float>() * y(colour), y(objects[2]->sampleDiffusion(hit)), static_cast<Float>(1e-5),
                             L"the product's albedo", LINE_INFO());

            model.objects.resize(1);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"anew", LINE_INFO());
        }

        // A table edited in place (a curve dragged in the explorer) takes the index that its table before the last
        // freed (the new one compiles before the old one goes), so the scene's colour spectra don't pile up: two in
        // turn, beside a table another object still holds
        // A measured metal's F0 and edge are two of the scene's colour spectra, shared by every material of the metal:
        // its hits take them as the specular channel and the edge of F82-tint; a metal by its colour has no edge
        TEST_METHOD(measuredMetalsTakeTheirF0AndEdgeSpectra)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel gold;
            gold.form.kind = FormKind::Sphere;
            gold.material.type = MaterialType::Metal;
            gold.material.metal = raytracer::spectral::Metal::Au;
            model.objects.push_back(gold);
            model.objects.push_back(gold);
            auto coloured = gold;
            coloured.material.metal.reset();
            model.objects.push_back(coloured);
            compiler.apply(model);
            // F0 and edge, and both again for the sensors
            Assert::AreEqual(ASizeT{4}, scene.getColorSpectra().size(), L"F0 and edge, shared", LINE_INFO());

            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const raytracer::SpectralContext context{
                static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
            };
            const auto f0 = reflectanceSpectrum(*metalReflectance(raytracer::spectral::Metal::Au))
                                ->meanAt(context.wavelengths, Bandwidth);
            const auto edge = reflectanceSpectrum(*metalEdgeReflectance(raytracer::spectral::Metal::Au))
                                  ->meanAt(context.wavelengths, Bandwidth);
            const auto& objects = scene.getSceneObjects();
            auto hit = raytracer::SceneIntersection();
            hit.object = objects[1].get();
            const auto surface = objects[1]->shade(hit, context);
            Assert::IsTrue(surface.edged, L"edged", LINE_INFO());
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(f0[lane], surface.specular.data[lane], static_cast<Float>(1e-6), L"F0", LINE_INFO());
                Assert::AreEqual(edge[lane], surface.specularEdge.data[lane], static_cast<Float>(1e-6), L"edge",
                                 LINE_INFO());
            }
            hit.object = objects[2].get();
            Assert::IsFalse(objects[2]->shade(hit, context).edged, L"by its colour", LINE_INFO());

            // another metal: four more, freed again when it goes
            model.objects[0].material.metal = raytracer::spectral::Metal::Cu;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{8}, scene.getColorSpectra().size(), L"copper's too", LINE_INFO());
            model.objects[0].material.metal = raytracer::spectral::Metal::Au;
            compiler.apply(model);
            model.objects[1].material.metal = raytracer::spectral::Metal::Ag;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{8}, scene.getColorSpectra().size(), L"silver's in copper's", LINE_INFO());
        }

        // A material's colour beyond the visible: the sensors' contexts see it there, the observer's nothing of it
        TEST_METHOD(coloursBeyondTheVisibleShowToSensorsAlone)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel leaf;
            leaf.form.kind = FormKind::Sphere;
            leaf.material.color = Color::grey(static_cast<Float>(0.1));
            model.objects.push_back(leaf);
            leaf.material.beyondVisible.nearInfrared = static_cast<Float>(0.6);
            model.objects.push_back(leaf);
            ObjectModel gold;
            gold.form.kind = FormKind::Sphere;
            gold.material.type = MaterialType::Metal;
            gold.material.metal = raytracer::spectral::Metal::Au;
            model.objects.push_back(gold);
            compiler.apply(model);

            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const auto& objects = scene.getSceneObjects();
            const auto hit = raytracer::FacetIntersection();
            const raytracer::SpectralContext eye{
                static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
            };
            const auto silicon = raytracer::spectral::builtInSensor(raytracer::spectral::Sensor::Silicon);
            const raytracer::SpectralContext sensor{
                static_cast<Float>(360), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra(),
                {}, silicon.get()
            };
            const auto plain = objects[0]->diffusionAt(hit, eye).data;
            const auto seen = objects[1]->diffusionAt(hit, eye).data;
            const auto sensed = objects[1]->diffusionAt(hit, sensor).data;
            const auto metal = raytracer::spectral::metalIOR(raytracer::spectral::Metal::Au, sensor.wavelengths);
            const auto f0 = ::shading::conductorReflectance(One<Float8>(), metal.n, metal.k);
            auto metalHit = raytracer::SceneIntersection();
            metalHit.object = objects[2].get();
            const auto reflected = objects[2]->shade(metalHit, sensor).specular.data;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(plain[lane], seen[lane], L"the eye's the same", LINE_INFO());
                const auto wavelength = sensor.wavelengths[lane];
                if (wavelength >= static_cast<Float>(750))
                {
                    Assert::AreEqual(
                        static_cast<Float>(0.6), sensed[lane], static_cast<Float>(1e-4), L"near infrared", LINE_INFO()
                    );
                }
                else if (wavelength <= static_cast<Float>(680))
                {
                    Assert::AreEqual(
                        static_cast<Float>(0.1), sensed[lane], static_cast<Float>(1e-4), L"the colour's", LINE_INFO()
                    );
                }
                Assert::AreEqual(f0[lane], reflected[lane], static_cast<Float>(0.02), L"gold", LINE_INFO());
            }

            // without it the table is free again
            const auto count = scene.getColorSpectra().size();
            model.objects[1].material.beyondVisible.nearInfrared = static_cast<Float>(0.4);
            compiler.apply(model);
            model.objects[1].material.beyondVisible.nearInfrared = static_cast<Float>(0.5);
            compiler.apply(model);
            Assert::AreEqual(count + One<ASizeT>(), scene.getColorSpectra().size(), L"reused", LINE_INFO());
        }

        // The temperatures in kelvins, edited in place
        TEST_METHOD(temperaturesReachTheScene)
        {
            constexpr auto Tolerance = static_cast<Float>(1e-3);
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.heat.air = static_cast<Float>(10);
            LightModel lamp;
            lamp.type = LightType::Sphere;
            lamp.temperature = static_cast<Float>(120);
            model.lights.push_back(lamp);
            ObjectModel object;
            object.form.kind = FormKind::Sphere;
            object.material.type = MaterialType::Metal;
            model.objects.push_back(object);
            object.temperature.celsius = static_cast<Float>(37);
            model.objects.push_back(object);
            compiler.apply(model);
            const auto& objects = scene.getSceneObjects();
            const auto kelvin = [&](const ASizeT index) { return objects[index]->getTemperature().kelvin; };
            Assert::AreEqual(static_cast<Float>(283.15), scene.getHeatSurroundings().air, Tolerance, L"air",
                             LINE_INFO());
            Assert::IsFalse(scene.getHeatSurroundings().sky.has_value(), L"a room", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(393.15), kelvin(0).value(), Tolerance, L"the lamp's", LINE_INFO());
            Assert::IsFalse(kelvin(1).has_value(), L"the air's", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(310.15), kelvin(2).value(), Tolerance, L"its own", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.05), objects[2]->getHeatProperties().emissivity, L"a metal's",
                             LINE_INFO());

            const auto* const before = objects[2].get();
            model.heat.sky = static_cast<Float>(-30);
            model.lights[0].temperature = static_cast<Float>(60);
            model.objects[0].temperature.celsius = static_cast<Float>(15);
            model.objects[1].temperature.pattern = ChannelModel::noiseOf(NoiseKind::Perlin, 2);
            model.objects[1].temperature.span = static_cast<Float>(4);
            model.objects[1].material.heat.emissivity = Half<Float>();
            compiler.apply(model);
            Assert::IsTrue(before == objects[2].get(), L"in place", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(243.15), scene.getHeatSurroundings().sky.value(), Tolerance, L"sky",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(333.15), kelvin(0).value(), Tolerance, L"the lamp cooler",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(288.15), kelvin(1).value(), Tolerance, L"given", LINE_INFO());
            Assert::IsTrue(objects[2]->getTemperature().pattern != nullptr, L"a pattern", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(4), objects[2]->getTemperature().span, L"its span", LINE_INFO());
            Assert::AreEqual(Half<Float>(), objects[2]->getHeatProperties().emissivity, L"emissivity", LINE_INFO());

            model.objects[0].temperature = {};
            compiler.apply(model);
            Assert::IsFalse(kelvin(1).has_value(), L"the air's again", LINE_INFO());
        }

        // Warm air rises from what is held warmer than the air, from lamps and from point lights, in still air
        TEST_METHOD(whatIsWarmHasAPlume)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            compiler.apply(model);
            Assert::IsTrue(scene.getHeatSurroundings().plumes == nullptr, L"nothing warm: none", LINE_INFO());

            ObjectModel kettle;
            kettle.form.kind = FormKind::Sphere;
            kettle.placement.scale = Float3(static_cast<Float>(0.1));
            kettle.placement.translation = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            kettle.temperature.celsius = static_cast<Float>(90);
            model.objects.push_back(kettle);
            ObjectModel ice = kettle;
            ice.temperature.celsius = Zero<Float>();
            model.objects.push_back(ice);
            ObjectModel shelf = kettle;
            shelf.temperature = {};
            model.objects.push_back(shelf);
            compiler.apply(model);
            const auto plumes = scene.getHeatSurroundings().plumes;
            Assert::IsTrue(plumes != nullptr, L"the kettle's", LINE_INFO());
            Assert::AreEqual(One<ASizeT>(), plumes->size(), L"not the ice's or the shelf's", LINE_INFO());
            const auto above = Float4(One<Float>(), static_cast<Float>(2.5), static_cast<Float>(3), One<Float>());
            const auto excess = x1(plumes->at(Zero<ASizeT>(), above).excess);
            // a sphere of 0.126 m^2 at 70 K above the air gives about 50 W to it: some kelvins 0.4 m above
            Assert::IsTrue(excess > One<Float>() && excess < static_cast<Float>(20),
                           (L"warm air above it: " + std::to_wstring(excess)).c_str(), LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.1), y(plumes->source(Zero<ASizeT>())), static_cast<Float>(0.01),
                             L"from its top", LINE_INFO());

            LightModel candle;
            candle.type = LightType::Point;
            candle.color = Color::blackbody(static_cast<Float>(1900));
            candle.position = Float3(static_cast<Float>(-2), Zero<Float>(), Zero<Float>());
            model.lights.push_back(candle);
            LightModel bulb;
            bulb.type = LightType::Sphere;
            bulb.color = Color::blackbody(static_cast<Float>(2856));
            model.lights.push_back(bulb);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{3}, scene.getHeatSurroundings().plumes->size(), L"the lights' too", LINE_INFO());

            model.heat.wind = One<Float>();
            compiler.apply(model);
            Assert::IsTrue(scene.getHeatSurroundings().plumes == nullptr, L"the wind takes them", LINE_INFO());
            model.heat.wind = Zero<Float>();
            model.objects[0].temperature.celsius = static_cast<Float>(20);
            model.lights.clear();
            compiler.apply(model);
            Assert::IsTrue(scene.getHeatSurroundings().plumes == nullptr, L"as warm as the air: none", LINE_INFO());
        }

        // The wind, the light's power, lamps by their efficacy, conductances, materials' own temperatures and the
        // fog's droplets, edited in place
        TEST_METHOD(whatWarmsTheSceneReachesIt)
        {
            constexpr auto Tolerance = static_cast<Float>(1e-3);
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel lamp;
            lamp.type = LightType::Sphere;
            model.lights.push_back(lamp);
            ObjectModel object;
            object.form.kind = FormKind::Sphere;
            object.temperature.celsius = static_cast<Float>(60);
            object.temperature.conductance = static_cast<Float>(20);
            model.objects.push_back(object);
            ObjectModel glowing;
            glowing.form.kind = FormKind::Sphere;
            glowing.material.type = MaterialType::Emissive;
            model.objects.push_back(glowing);
            model.fogs.emplace_back();
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            Assert::AreEqual(Zero<Float>(), scene.getHeatSurroundings().convection, L"still air", LINE_INFO());
            Assert::AreEqual(One<Float>(), scene.getHeatSurroundings().buoyancy, L"which rises", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(500), scene.getHeatSurroundings().illuminance, L"an office's",
                             LINE_INFO());
            Assert::IsFalse(objects[0]->getTemperature().kelvin.has_value(), L"the lamp settles", LINE_INFO());
            const auto power = objects[0]->getTemperature().power;
            Assert::IsTrue(power > Zero<Float>(), L"warmed by its power", LINE_INFO());
            const auto told = compiler.lightInfos()[0].celsius;
            Assert::IsTrue(told && *told > model.heat.air + One<Float>(), L"which the explorer shows", LINE_INFO());
            Assert::IsTrue(objects[1]->getTemperature().conductance == static_cast<Float>(20), L"passes", LINE_INFO());
            const auto watts = objects[2]->getHeatProperties().wattsPerLumen;
            Assert::IsTrue(watts > Zero<Float>(), L"what glows is warm", LINE_INFO());
            const auto* const dense = scene.getHeatFog();
            Assert::IsTrue(dense != nullptr, L"the fog takes heat", LINE_INFO());

            const auto* const before = objects[0].get();
            model.heat.wind = Two<Float>();
            model.heat.whiteIlluminance = static_cast<Float>(50);
            model.lights[0].efficacy = One<Float>();
            model.objects[1].material.heat.efficacy = One<Float>();
            model.objects[0].material.heat.temperature = TemperatureModel{static_cast<Float>(5)};
            compiler.apply(model);
            Assert::IsTrue(before == objects[0].get(), L"in place", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(6), scene.getHeatSurroundings().convection, Tolerance, L"wind",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(50), scene.getHeatSurroundings().illuminance, L"dimmer", LINE_INFO());
            Assert::IsTrue(objects[0]->getTemperature().power > static_cast<Float>(10) * power, L"a poor lamp",
                           LINE_INFO());
            Assert::IsTrue(objects[2]->getHeatProperties().wattsPerLumen > static_cast<Float>(10) * watts,
                           L"a poor glow", LINE_INFO());

            model.lights[0].temperature = static_cast<Float>(70);
            compiler.apply(model);
            Assert::IsTrue(compiler.lightInfos()[0].celsius.has_value(), L"told", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(70), *compiler.lightInfos()[0].celsius, Tolerance, L"as given",
                             LINE_INFO());
        }

        // Plants that glow light the fog as objects do: those that stand there now, in their colour
        TEST_METHOD(glowingPlantsLightTheFog)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel hills;
            hills.form = FormModel::of(FormKind::Landscape);
            hills.form.landscape.size = Float2(static_cast<Float>(20));
            hills.form.landscape.resolution = 16;
            PlantsModel lamps;
            lamps.plant.form.kind = FormKind::Sphere;
            lamps.plant.material.type = MaterialType::Emissive;
            lamps.plant.material.color = Color::linearSRGB(One<Float>(), Zero<Float>(), Zero<Float>());
            lamps.density = static_cast<Float>(0.05);
            lamps.spacing = Two<Float>();
            hills.plants = {lamps};
            model.objects.push_back(hills);
            compiler.apply(model);
            const auto count = [&] { return compiler.objectInfo(0).landscape->plants[0].count; };
            Assert::IsTrue(count() > ASizeT{4} && scene.getGlows().empty(), L"no fog to light", LINE_INFO());

            model.fogs.emplace_back();
            compiler.apply(model);
            Assert::AreEqual(count(), scene.getGlows().size(), L"one each", LINE_INFO());
            Assert::IsTrue(y(scene.getGlows()[0]->emittance.rgb()) == Zero<Float>(), L"red", LINE_INFO());
            const auto place = scene.getGlows()[0]->position;

            // in place: another colour, and the hills moved
            model.objects[0].plants[0].plant.material.color =
                Color::linearSRGB(One<Float>(), One<Float>(), Zero<Float>());
            model.objects[0].placement.translation = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            compiler.apply(model);
            Assert::AreEqual(count(), scene.getGlows().size(), L"as many", LINE_INFO());
            Assert::IsTrue(y(scene.getGlows()[0]->emittance.rgb()) > Zero<Float>(), L"yellow", LINE_INFO());
            Assert::AreEqual(
                y(place) + Two<Float>(), y(scene.getGlows()[0]->position), static_cast<Float>(1e-4), L"moved with them",
                LINE_INFO()
            );

            model.objects[0].plants[0].density = static_cast<Float>(0.02);
            compiler.apply(model);
            Assert::AreEqual(count(), scene.getGlows().size(), L"those that are left", LINE_INFO());
            model.fogs.clear();
            compiler.apply(model);
            Assert::IsTrue(scene.getGlows().empty(), L"none without fog", LINE_INFO());
        }

        // The fungi of a dead tree light the fog where they glow, and those of a landscape's trees too
        TEST_METHOD(glowingFungiLightTheFog)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            const auto preset = treePreset(TreePreset::Conifer);
            ObjectModel tree;
            tree.form = preset.form;
            tree.material = preset.material;
            tree.form.tree.condition.yearsDead = static_cast<Float>(12);
            tree.form.tree.condition.fungi = static_cast<Float>(6);
            MaterialModel glow;
            glow.type = MaterialType::Emissive;
            glow.color = Color::linearSRGB(Zero<Float>(), One<Float>(), Zero<Float>());
            tree.meshMaterials = {{raytracer::Mesh::TreeFungiMaterial, glow}};
            SceneModel model;
            model.objects = {tree};
            model.fogs.emplace_back();
            compiler.apply(model);
            Assert::AreEqual(One<ASizeT>(), scene.getGlows().size(), L"its fungi", LINE_INFO());
            const auto& light = *scene.getGlows().front();
            Assert::IsTrue(light.form && light.form->emittingArea > Zero<Float>(), L"by their form", LINE_INFO());
            Assert::IsTrue(x(light.emittance.rgb()) == Zero<Float>() && y(light.emittance.rgb()) > Zero<Float>(),
                           L"green", LINE_INFO());

            // dark ones don't, moved ones keep their form
            model.objects[0].placement.translation = OneX<Float3>();
            compiler.apply(model);
            Assert::AreEqual(One<Float>(), x(scene.getGlows().front()->position), L"moved", LINE_INFO());
            model.objects[0].meshMaterials.clear();
            compiler.apply(model);
            Assert::IsTrue(scene.getGlows().empty(), L"dark", LINE_INFO());
        }

        // What the heat of hours before goes by: a physical sky's day, the air's, the scene's size, the substances
        TEST_METHOD(theHeatKnowsTheDay)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel object;
            object.form.kind = FormKind::Sphere;
            object.material.heat.substance = Substance::Brick;
            model.objects.push_back(object);
            model.heat.dailyRange = static_cast<Float>(12);
            model.heat.unitsPerMeter = static_cast<Float>(10);
            compiler.apply(model);
            const auto& surroundings = scene.getHeatSurroundings();
            Assert::IsTrue(surroundings.skyCourse == nullptr, L"no sky, no day", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), surroundings.dailySwing, L"nor the air's", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), surroundings.unitsPerMeter, L"its size", LINE_INFO());
            const auto vapour = surroundings.waterVapour;
            Assert::IsTrue(vapour && *vapour > static_cast<Float>(8) && *vapour < static_cast<Float>(9), L"8.6 g / m^3",
                           LINE_INFO());
            const auto& conduction = scene.getSceneObjects()[0]->getHeatProperties().conduction;
            Assert::AreEqual(static_cast<Float>(0.77), conduction.conductivity, L"brick", LINE_INFO());

            const auto* const before = scene.getSceneObjects()[0].get();
            model.heat.humidity = Zero<Float>();
            model.objects[0].material.heat.substance = Substance::Wood;
            compiler.apply(model);
            Assert::IsTrue(before == scene.getSceneObjects()[0].get(), L"in place", LINE_INFO());
            Assert::IsTrue(surroundings.waterVapour == Zero<Float>(), L"dry", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.13), scene.getSceneObjects()[0]->getHeatProperties().conduction
                             .conductivity, L"wood", LINE_INFO());

            model.background.kind = BackgroundKind::Sky;
            model.background.latitude = static_cast<Float>(50);
            model.background.day = static_cast<Float>(80);
            model.background.time = static_cast<Float>(18.5);
            compiler.apply(model);
            const auto& course = scene.getHeatSurroundings().skyCourse;
            Assert::IsTrue(course != nullptr, L"the sky's day", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(6), scene.getHeatSurroundings().dailySwing, L"to either side",
                             LINE_INFO());
            const auto hour = scene.getHeatSurroundings().hour;
            Assert::AreEqual(static_cast<Float>(18.5), hour, L"the sky's time", LINE_INFO());
            // the equinox half an hour after sunset: six hours ago nearly noon, twelve hours ago just before sunrise
            const auto range = raytracer::radiometer()->getRange();
            course->prepare(
                raytracer::SpectralContext(range.heroAt(Half<Float>()), range.step(), raytracer::radiometer().get())
            );
            const auto sun = [&](const double hoursAgo)
            {
                return horizontalSum(course->ago(static_cast<Float>(hoursAgo * 3600)).sun(0).irradiance.data);
            };
            Assert::AreEqual(Zero<Float>(), sun(0), L"set", LINE_INFO());
            Assert::IsTrue(sun(6) > sun(2) && sun(2) > Zero<Float>(), L"the day's", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), sun(14), L"the night's", LINE_INFO());

            // a further sun a quarter of the sky behind it is still up, and has its own day
            auto& second = model.background.suns.emplace_back();
            second.orbit.distance = static_cast<Float>(3e8);
            second.orbit.period = static_cast<Float>(1e6);
            const auto standsHigh = [&](const double start)
            {
                second.orbit.start = static_cast<Float>(start);
                return celestialPlaces(model.background).suns[1].elevation;
            };
            auto best = 0.0;
            for (auto start = 10.0; start < 360.0; start += 10.0)
            {
                best = standsHigh(start) > standsHigh(best) ? start : best;
            }
            second.orbit.start = static_cast<Float>(best);
            compiler.apply(model);
            const auto& both = scene.getHeatSurroundings().skyCourse;
            both->prepare(
                raytracer::SpectralContext(range.heroAt(Half<Float>()), range.step(), raytracer::radiometer().get())
            );
            const auto lightOf = [&](const double hoursAgo, const ASizeT index)
            {
                return horizontalSum(both->ago(static_cast<Float>(hoursAgo * 3600)).sun(index).irradiance.data);
            };
            Assert::AreEqual(Two<ASizeT>(), both->ago(Zero<Float>()).suns.size(), L"two suns", LINE_INFO());
            Assert::IsTrue(lightOf(0, 0) == Zero<Float>() && lightOf(0, 1) > Zero<Float>(), L"the second's evening",
                           LINE_INFO());
            Assert::IsTrue(lightOf(6, 0) > Zero<Float>() && lightOf(12, 1) == Zero<Float>(), L"each its own day",
                           LINE_INFO());
        }

        // A physical sky brings its own clear sky and the light its exposure stands for; what is given goes first
        TEST_METHOD(aSkyTellsItsTemperatureAndItsLight)
        {
            HeatModel heat;
            BackgroundModel background;
            Assert::IsFalse(SceneCompiler::skyTemperature(heat, background).has_value(), L"a room", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(500), SceneCompiler::whiteIlluminance(heat, background), L"an office's",
                             LINE_INFO());
            background.kind = BackgroundKind::Sky;
            background.brightness = Two<Float>();
            Assert::IsTrue(
                SceneCompiler::skyTemperature(heat, background) == heat.air - static_cast<Float>(40), L"a clear sky",
                LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(50000), SceneCompiler::whiteIlluminance(heat, background), One<Float>(),
                             L"its exposure", LINE_INFO());
            heat.sky = Zero<Float>();
            heat.whiteIlluminance = Zero<Float>();
            Assert::IsTrue(SceneCompiler::skyTemperature(heat, background) == Zero<Float>(), L"given", LINE_INFO());
            const auto none = SceneCompiler::whiteIlluminance(heat, background);
            Assert::AreEqual(Zero<Float>(), none, L"no power", LINE_INFO());
        }

        // In space nothing but radiation takes heat away, all around to 2.7 K, and the suns' day goes on; a station's
        // air has a pressure of its own
        TEST_METHOD(spaceHasNoAirToWarm)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.objects.emplace_back();
            model.heat.wind = static_cast<Float>(3);
            compiler.apply(model);
            const auto& surroundings = scene.getHeatSurroundings();
            Assert::AreEqual(static_cast<Float>(9), surroundings.convection, L"the wind's", LINE_INFO());
            Assert::AreEqual(One<Float>(), surroundings.buoyancy, L"the Earth's air", LINE_INFO());

            model.heat.pressure = static_cast<Float>(0.64);
            compiler.apply(model);
            Assert::AreEqual(static_cast<Float>(9 * 0.01742), surroundings.convection, static_cast<Float>(1e-3),
                             L"Mars' wind", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.0342), surroundings.buoyancy, static_cast<Float>(1e-4),
                             L"Mars' own flow", LINE_INFO());

            model.heat.pressure.reset();
            model.background.kind = BackgroundKind::Sky;
            model.background.air = false;
            model.background.sun.orbit.eccentricity = Zero<Float>();
            compiler.apply(model);
            Assert::AreEqual(Zero<Float>(), surroundings.convection, L"no wind", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), surroundings.buoyancy, L"none of its own", LINE_INFO());
            Assert::IsTrue(surroundings.withoutAir && !surroundings.waterVapour, L"space", LINE_INFO());
            Assert::IsTrue(surroundings.heavens == nullptr, L"nothing in it", LINE_INFO());
            model.background.bodies.emplace_back();
            compiler.apply(model);
            Assert::IsTrue(surroundings.heavens && surroundings.heavens->getBodies().size() == One<ASizeT>(),
                           L"a warm moon", LINE_INFO());
            model.background.bodies.clear();
            compiler.apply(model);
            Assert::IsTrue(surroundings.heavens == nullptr, L"gone", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.7255), *surroundings.sky, static_cast<Float>(1e-3), L"its cold",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(278.3), surroundings.air, static_cast<Float>(0.2), L"a ball's",
                             LINE_INFO());
            Assert::IsTrue(surroundings.skyCourse != nullptr, L"the sun's day", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100000), surroundings.illuminance, One<Float>(), L"its exposure",
                             LINE_INFO());

            model.heat.pressure = HeatModel::EarthsPressure;
            model.background.sun.brightness = Zero<Float>();
            compiler.apply(model);
            Assert::AreEqual(static_cast<Float>(293.15), surroundings.air, static_cast<Float>(1e-3), L"a station's air",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(9), surroundings.convection, L"it blows", LINE_INFO());
            Assert::IsTrue(surroundings.skyCourse == nullptr, L"no sun, no day", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(500), surroundings.illuminance, L"its lamps'", LINE_INFO());
        }

        TEST_METHOD(dispersiveDielectricsShadeWithAnIndexPerWavelength)
        {
            // a glass of crown glass, one of the same index without dispersion and one by its Abbe number: the hit's
            // indices at the context's wavelengths, the d line's in the refraction eta
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel crown;
            crown.form.kind = FormKind::Sphere;
            crown.material.type = MaterialType::Dielectric;
            crown.material.glass = raytracer::spectral::Glass::BK7;
            model.objects.push_back(crown);
            auto plain = crown;
            plain.material.glass.reset();
            plain.material.ior = raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::BK7);
            model.objects.push_back(plain);
            auto cauchy = plain;
            cauchy.material.abbeNumber = static_cast<Float>(30);
            model.objects.push_back(cauchy);
            compiler.apply(model);

            const raytracer::SpectralContext context{
                static_cast<Float>(401), raytracer::RGBS{}, scene.getLights(), static_cast<Float>(6.25),
                scene.getColorSpectra()
            };
            const auto nd = raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::BK7);
            const auto& objects = scene.getSceneObjects();
            auto hit = raytracer::SceneIntersection();
            hit.object = objects[0].get();
            const auto surface = objects[0]->shade(hit, context);
            Assert::IsTrue(surface.dispersive, L"dispersive", LINE_INFO());
            Assert::AreEqual(nd, y(surface.refractionEta), static_cast<Float>(1e-6), L"n_d", LINE_INFO());
            const auto expected =
                raytracer::spectral::Dispersion::of(raytracer::spectral::Glass::BK7).indicesAt(nd, context.wavelengths);
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(expected[lane], surface.refractionIndices[lane], static_cast<Float>(1e-6), L"n",
                                 LINE_INFO());
            }
            hit.object = objects[1].get();
            Assert::IsFalse(objects[1]->shade(hit, context).dispersive, L"the same index, not dispersive", LINE_INFO());
            hit.object = objects[2].get();
            const auto byAbbe = objects[2]->shade(hit, context);
            Assert::IsTrue(byAbbe.dispersive, L"by the Abbe number", LINE_INFO());
            Assert::IsTrue(
                byAbbe.refractionIndices[0] > byAbbe.refractionIndices[7], L"blue refracts more", LINE_INFO()
            );

            // the glass goes again in place
            model.objects[0].material.glass.reset();
            compiler.apply(model);
            hit.object = objects[0].get();
            Assert::IsFalse(objects[0]->shade(hit, context).dispersive, L"edited in place", LINE_INFO());
        }

        TEST_METHOD(bumpsTakeAnyChannelAndChangeInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel sphere;
            sphere.form.kind = FormKind::Sphere;
            model.objects.push_back(sphere);
            sphere.material.bumpHeight = static_cast<Float>(0.02);
            sphere.placement.translation = Float3(static_cast<Float>(5), Zero<Float>(), Zero<Float>());
            model.objects.push_back(sphere);
            compiler.apply(model);
            const auto* const smooth = scene.getSceneObjects()[0].get();
            const auto* const bumpy = scene.getSceneObjects()[1].get();
            Assert::IsTrue(bumpy->takesWidth(), L"a noise takes the ray's width", LINE_INFO());
            Assert::IsFalse(smooth->takesWidth(), L"a smooth one doesn't", LINE_INFO());

            const auto normal = Float4(static_cast<Float>(0.6), static_cast<Float>(0.8), Zero<Float>(), Zero<Float>());
            const auto bentNormal = [&normal](const raytracer::SceneObject& object)
            {
                raytracer::SceneIntersection hit;
                hit.msVertex = oneW(normal);
                hit.vertex = hit.msVertex;
                hit.msSurfaceNormal = normal;
                hit.surfaceNormal = normal;
                hit.smoothedNormal = normal;
                hit.texCoords = Float4(
                    static_cast<Float>(0.3), static_cast<Float>(0.4), static_cast<Float>(0.7), One<Float>()
                );
                object.bendNormal(hit, -normal);
                return hit.smoothedNormal;
            };
            const auto bends = [&](const raytracer::SceneObject& object)
            {
                return dot3(bentNormal(object), normal) < static_cast<Float>(0.999999);
            };
            const auto bent = bentNormal(*bumpy);
            Assert::IsTrue(bends(*bumpy), L"bent", LINE_INFO());
            Assert::IsTrue(allTrue(bentNormal(*smooth) == normal), L"as it was", LINE_INFO());

            // other bumps, in place
            auto& material = model.objects[1].material;
            auto& channel = material.channelOverride(MaterialChannel::Bump);
            auto noise = SolidNoiseModel{};
            noise.seed = 2;
            channel = ChannelModel::solidNoiseOf(noise);
            compiler.apply(model);
            Assert::IsTrue(bumpy == scene.getSceneObjects()[1].get(), L"in place", LINE_INFO());
            Assert::IsTrue(bends(*bumpy), L"another noise", LINE_INFO());
            Assert::IsFalse(allTrue(bentNormal(*bumpy) == bent), L"another seed", LINE_INFO());

            // the channel is any: noise over the texture coordinates, a product, layers
            channel = ChannelModel::noiseOf(NoiseKind::Perlin, 4);
            compiler.apply(model);
            Assert::IsTrue(bends(*bumpy), L"noise", LINE_INFO());
            channel = ChannelModel::product(
                {ChannelModel::solidNoiseOf(noise), ChannelModel::constant(Color::grey(Half<Float>()))}
            );
            compiler.apply(model);
            Assert::IsTrue(bends(*bumpy), L"a product", LINE_INFO());
            auto upper = ChannelModel::solidNoiseOf(noise);
            upper.place.lowest = Half<Float>();
            channel = ChannelModel::layered({ChannelModel::constant(Color::grey(Half<Float>())), upper});
            compiler.apply(model);
            Assert::IsTrue(bends(*bumpy), L"layers", LINE_INFO());

            // one value everywhere is flat, and so is no height
            channel = ChannelModel::constant(Color::grey(One<Float>()));
            compiler.apply(model);
            Assert::IsTrue(allTrue(bentNormal(*bumpy) == normal), L"flat", LINE_INFO());
            channel.reset();
            material.bumpHeight = Zero<Float>();
            compiler.apply(model);
            Assert::IsFalse(bumpy->takesWidth(), L"no height, no bumps", LINE_INFO());
            Assert::IsTrue(allTrue(bentNormal(*bumpy) == normal), L"smooth", LINE_INFO());
        }

        TEST_METHOD(wavesAreAsLargeAsTheScenesMetres)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel lake;
            lake.form.kind = FormKind::Plane;
            lake.placement.rotation = Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>());
            lake.material.type = MaterialType::Dielectric;
            lake.material.channelOverride(MaterialChannel::Bump) = ChannelModel::wavesOf({});
            model.objects.push_back(lake);
            compiler.apply(model);
            const auto* const object = scene.getSceneObjects()[0].get();
            const auto normalAt = [object](const Float unitsPerMeter)
            {
                raytracer::SceneIntersection hit;
                hit.vertex = Float4(
                    Two<Float>() * unitsPerMeter, Zero<Float>(), OneHalf<Float>() * unitsPerMeter, One<Float>()
                );
                hit.surfaceNormal = OneY<Float4>();
                hit.smoothedNormal = hit.surfaceNormal;
                hit.width = static_cast<Float>(0.05) * unitsPerMeter;
                object->bendNormal(hit, -OneY<Float4>());
                return hit.smoothedNormal;
            };
            const auto inMetres = normalAt(One<Float>());
            Assert::IsTrue(y(inMetres) < static_cast<Float>(0.99999), L"waves without a bump height", LINE_INFO());

            // the same waves ten times as large, though nothing of the object changed
            const auto ten = static_cast<Float>(10);
            model.heat.unitsPerMeter = ten;
            compiler.apply(model);
            Assert::IsTrue(object == scene.getSceneObjects()[0].get(), L"in place", LINE_INFO());
            Assert::IsTrue(
                allTrue(abs(normalAt(ten) - inMetres) < Float4(static_cast<Float>(1e-4))), L"the same slopes",
                LINE_INFO()
            );

            model.objects[0].material.channelOverride(MaterialChannel::Bump)->waves.wind = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(allTrue(normalAt(ten) == OneY<Float4>()), L"still water is level", LINE_INFO());
        }

        TEST_METHOD(wavesStandOutOfLevelWater)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel pool;
            pool.form.kind = FormKind::Box;
            pool.placement.scale = Float3(static_cast<Float>(5), One<Float>(), static_cast<Float>(3));
            pool.material.type = MaterialType::Dielectric;
            pool.material.channelOverride(MaterialChannel::Bump) = ChannelModel::wavesOf({});
            model.objects.push_back(pool);
            compiler.apply(model);
            const auto* const object = scene.getSceneObjects()[0].get();
            const auto water = [object]
            {
                return dynamic_cast<const raytracer::WavyForm*>(object->getForm());
            };
            auto& placement = model.objects[0].placement;
            auto& waves = model.objects[0].material.channelOverride(MaterialChannel::Bump)->waves;
            Assert::IsNotNull(water(), L"a surface with waves", LINE_INFO());
            Assert::AreEqual(One<Float>(), water()->getLevel(), static_cast<Float>(1e-4), L"on its top", LINE_INFO());
            const auto height = [&water] { return water()->getWaves()->significantHeight(); };
            const auto ofAPool = height();
            Assert::IsTrue(ofAPool > Zero<Float>(), L"waves", LINE_INFO());

            // the same water elsewhere, with the waves of its size
            const auto pooled = water()->getWaves();
            placement.translation = Float3(One<Float>(), static_cast<Float>(-4), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(object == scene.getSceneObjects()[0].get(), L"in place", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(-3), water()->getLevel(), static_cast<Float>(1e-4), L"with it", LINE_INFO()
            );
            Assert::IsTrue(pooled == water()->getWaves(), L"the same waves", LINE_INFO());

            // over a longer water they are higher, and so where the wind has come over more of it
            placement.scale = Float3(static_cast<Float>(50), One<Float>(), static_cast<Float>(30));
            compiler.apply(model);
            const auto ofALake = height();
            Assert::IsTrue(ofALake > OneHalf<Float>() * ofAPool, L"a lake's", LINE_INFO());
            waves.fetch = static_cast<Float>(10000);
            compiler.apply(model);
            Assert::IsTrue(height() > OneHalf<Float>() * ofALake, L"a sea's", LINE_INFO());

            // a top that isn't level has no water standing on it: its waves are in the normals alone
            placement.rotation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(20));
            compiler.apply(model);
            Assert::IsNull(water(), L"tilted", LINE_INFO());
            placement.rotation = Zero<Float3>();
            compiler.apply(model);
            Assert::IsNotNull(water(), L"level again", LINE_INFO());

            // and none without waves
            model.objects[0].material.channelOverride(MaterialChannel::Bump).reset();
            compiler.apply(model);
            Assert::IsNull(water(), L"still", LINE_INFO());
            Assert::IsTrue(object == scene.getSceneObjects()[0].get(), L"still in place", LINE_INFO());
        }

        TEST_METHOD(layersCompileToTheirPlaces)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel sphere;
            sphere.form.kind = FormKind::Sphere;
            const auto grey = [](const double value)
            {
                return ChannelModel::constant(Color::grey(static_cast<Float>(value)));
            };
            auto snow = grey(0.9);
            snow.place.lowest = static_cast<Float>(10);
            auto grass = grey(0.4);
            grass.place.steepest = static_cast<Float>(30);
            sphere.material.channelOverride(MaterialChannel::Diffusion) =
                ChannelModel::layered({grey(0.1), grass, snow});
            model.objects.push_back(sphere);
            compiler.apply(model);

            const auto* const object = scene.getSceneObjects()[0].get();
            const auto diffusionAt = [object](const double height, const Float4& normal)
            {
                raytracer::FacetIntersection hit{};
                hit.vertex = Float4(Zero<Float>(), static_cast<Float>(height), Zero<Float>(), One<Float>());
                hit.smoothedNormal = normal;
                return x(object->getDiffusionShader()->sample(*object, hit));
            };
            constexpr auto Tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(static_cast<Float>(0.1), diffusionAt(0.0, OneX<Float4>()), Tolerance, L"rock", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), diffusionAt(0.0, OneY<Float4>()), Tolerance, L"grass", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), diffusionAt(0.0, -OneY<Float4>()), Tolerance, L"below", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9), diffusionAt(11.0, OneY<Float4>()), Tolerance, L"snow", LINE_INFO());

            // a channel without layers is black, not a crash
            model.objects[0].material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::layered({});
            compiler.apply(model);
            Assert::AreEqual(Zero<Float>(), diffusionAt(0.0, OneY<Float4>()), L"none", LINE_INFO());
        }

        TEST_METHOD(filmsCompileToTheirThicknessTimesTheChannel)
        {
            // a soap bubble of 400 nm, one whose thickness an image varies, and glass without a film
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel bubble;
            bubble.form.kind = FormKind::Sphere;
            bubble.material.type = MaterialType::Dielectric;
            bubble.material.ior = One<Float>();
            bubble.material.filmThickness = static_cast<Float>(400);
            bubble.material.filmIor = static_cast<Float>(1.34);
            model.objects.push_back(bubble);
            auto varied = bubble;
            varied.material.channelOverride(MaterialChannel::Film) = ChannelModel::constant(Color::grey(Half<Float>()));
            model.objects.push_back(varied);
            auto noisy = bubble;
            noisy.material.channelOverride(MaterialChannel::Film) = ChannelModel::noiseOf(NoiseKind::Perlin, 2);
            model.objects.push_back(noisy);
            auto bare = bubble;
            bare.material.filmThickness = Zero<Float>();
            model.objects.push_back(bare);
            compiler.apply(model);

            const raytracer::SpectralContext context{
                static_cast<Float>(401), raytracer::RGBS{}, scene.getLights(), static_cast<Float>(6.25),
                scene.getColorSpectra()
            };
            const auto& objects = scene.getSceneObjects();
            auto hit = raytracer::SceneIntersection();
            hit.vertex = Float4(static_cast<Float>(0.3), static_cast<Float>(0.4), static_cast<Float>(0.5), One<Float>());
            // the thickness of a surface's film by its first wavelength's phase
            const auto thicknessOf = [&](const ASizeT index)
            {
                hit.object = objects[index].get();
                const auto film = objects[index]->filmAt(hit, context);
                return film ? x1(film->phases * context.wavelengths) / (static_cast<Float>(4) * Pi<Float>())
                            : Zero<Float>();
            };
            Assert::AreEqual(static_cast<Float>(400), thicknessOf(0), static_cast<Float>(0.01), L"400 nm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.34), objects[0]->filmAt(hit, context)->index,
                             static_cast<Float>(1e-6), L"its index", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(200), thicknessOf(1), static_cast<Float>(0.01), L"half of it",
                             LINE_INFO());
            const auto noise = objects[2]->getFilmThicknessShader();
            Assert::IsNotNull(dynamic_cast<const raytracer::Resources::MultiplyByConstMaterialShader*>(noise),
                              L"the noise times the thickness", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), thicknessOf(3), L"no film", LINE_INFO());
            Assert::IsNull(objects[3]->getFilmThicknessShader(), L"nor a shader", LINE_INFO());

            // the film goes and comes in place
            model.objects[0].material.filmThickness = Zero<Float>();
            model.objects[3].material.filmThickness = static_cast<Float>(250);
            compiler.apply(model);
            Assert::AreEqual(Zero<Float>(), thicknessOf(0), L"gone", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(250), thicknessOf(3), static_cast<Float>(0.01), L"new", LINE_INFO());
        }

        TEST_METHOD(measuredAbsorptionAndScatteringTakeTheirSpectra)
        {
            // a dielectric whose light has a measured colour after 2 (from 0.25 at 400 nm to 0.81 at 700 nm), and a
            // subsurface material of a measured tint (0.5 to 1) over 0.1: the lengths per wavelength from the spectra,
            // for shade() and for shadow rays alike
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            const auto absorption = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(300),
                std::vector<Float>{static_cast<Float>(0.25), static_cast<Float>(0.81)}
            });
            const auto tint = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(300), std::vector<Float>{Half<Float>(), One<Float>()}
            });
            SceneModel model;
            ObjectModel glass;
            glass.form.kind = FormKind::Sphere;
            glass.material.type = MaterialType::Dielectric;
            glass.material.absorptionColor = Color::ofSpectrum(absorption);
            glass.material.absorptionDistance = Two<Float>();
            model.objects.push_back(glass);
            ObjectModel wax = glass;
            wax.material.type = MaterialType::Subsurface;
            wax.material.scatteringTint = Color::ofSpectrum(tint);
            wax.material.scatteringDistance = static_cast<Float>(0.1);
            model.objects.push_back(wax);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, scene.getColorSpectra().size(), L"the colour and the tint", LINE_INFO());

            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const raytracer::SpectralContext context{
                static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
            };
            const auto transmitted = reflectanceSpectrum(*absorption)->meanAt(context.wavelengths, Bandwidth);
            const auto tinted = reflectanceSpectrum(*tint)->meanAt(context.wavelengths, Bandwidth);
            const auto& objects = scene.getSceneObjects();
            auto hit = raytracer::SceneIntersection();
            hit.object = objects[0].get();
            const auto lengths = objects[0]->shade(hit, context).transmittance;
            const auto shadowLengths = objects[0]->absorptionLengthsAt(hit, context);
            hit.object = objects[1].get();
            const auto meanFreePaths = objects[1]->shade(hit, context).subsurface;
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                const auto expected = -Two<Float>() / std::log(transmitted[lane]);
                Assert::AreEqual(expected, lengths.data[lane], static_cast<Float>(1e-5) * expected, L"absorption",
                                 LINE_INFO());
                Assert::AreEqual(lengths.data[lane], shadowLengths.data[lane], L"for shadow rays", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(0.1) * tinted[lane], meanFreePaths.data[lane],
                                 static_cast<Float>(1e-6), L"scattering", LINE_INFO());
            }
            Assert::IsTrue(transmitted[0] != transmitted[1], L"lengths that differ by wavelength", LINE_INFO());

            // back to RGB colours: the spectra go
            model.objects[0].material.absorptionColor = Color::grey(Half<Float>());
            model.objects[1].material.scatteringTint = Color::grey(One<Float>());
            compiler.apply(model);
            hit.object = objects[0].get();
            Assert::AreEqual(
                x1(context.absorptionLengthsFromRGB(objects[0]->sampleTransmittance(hit)).data),
                x1(objects[0]->shade(hit, context).transmittance.data), L"RGB lengths", LINE_INFO()
            );
        }

        // Lamps, narrow bands and measured emissions glow in their own spectra where what takes them is light (an
        // emissive material, the ambient light, a colour background), at luminance 1 times the brightness, and count
        // as light in the contexts; an RGB glow and a colour background scale by their brightness too, a lamp as a
        // reflectance takes its colour
        TEST_METHOD(emitterColoursOfWhatIsntALightEmitTheirSpectra)
        {
            namespace spectral = raytracer::spectral;
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel neon;
            neon.form.kind = FormKind::Box;
            neon.material.type = MaterialType::Emissive;
            neon.material.color = Color::ofLamp(spectral::Lamp::Neon);
            neon.material.brightness = static_cast<Float>(3);
            model.objects.push_back(neon);
            auto laser = neon;
            laser.material.color = Color::narrowBand(static_cast<Float>(532), Zero<Float>());
            laser.material.brightness = One<Float>();
            model.objects.push_back(laser);
            auto glow = neon;
            glow.material.color = Color::linearSRGB(Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.125));
            glow.material.brightness = Two<Float>();
            model.objects.push_back(glow);
            auto reflecting = neon;
            reflecting.material.type = MaterialType::Matte;
            model.objects.push_back(reflecting);
            model.ambient.color = Color::ofLamp(spectral::Lamp::F11);
            model.ambient.brightness = Half<Float>();
            const auto emission = std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(400), static_cast<Float>(100),
                std::vector<Float>{
                    static_cast<Float>(0.2), static_cast<Float>(0.6), One<Float>(), static_cast<Float>(0.4)
                }
            });
            model.background.color = Color::ofEmission(emission);
            model.background.brightness = Two<Float>();
            compiler.apply(model);

            Assert::AreEqual(ASizeT{4}, scene.getColorSpectra().size(), L"neon, the laser, F11, the emission",
                             LINE_INFO());
            for (const auto luminance : scene.getColorLightLuminances())
            {
                Assert::AreEqual(One<Float>(), luminance, static_cast<Float>(1e-4), L"light of luminance 1",
                                 LINE_INFO());
            }
            // a full render's stratum around 532 nm (lane 3: 532.5)
            const auto bandwidth = spectral::DELTA_LAMBDA / static_cast<Float>(9);
            const auto context = scene.createSpectralContext(static_cast<Float>(382.5), bandwidth);
            const auto& objects = scene.getSceneObjects();
            const auto emittanceOf = [&](const ASizeT index)
            {
                auto hit = raytracer::SceneIntersection();
                hit.object = objects[index].get();
                return objects[index]->shade(hit, context).emittance.data;
            };
            const auto neonLight = spectral::lampSpectrum(spectral::Lamp::Neon)->meanAt(context.wavelengths, bandwidth);
            const auto laserLight = spectral::CumulativeSpectrum::narrowBand(static_cast<Float>(532), Zero<Float>())
                                        .meanAt(context.wavelengths, bandwidth);
            const auto ambient = spectral::lampSpectrum(spectral::Lamp::F11)->meanAt(context.wavelengths, bandwidth);
            const auto background = emissionSpectrum(*emission)->meanAt(context.wavelengths, bandwidth);
            const auto shown =
                scene.getBackgroundShader()->sample(scene, raytracer::BackgroundQuery{OneY<Float4>(), context});
            const auto neonEmittance = emittanceOf(0);
            const auto laserEmittance = emittanceOf(1);
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                const auto tolerance = static_cast<Float>(1e-5);
                Assert::AreEqual(static_cast<Float>(3) * neonLight[lane], neonEmittance[lane],
                                 tolerance * neonLight[lane], L"neon's lines, times the brightness", LINE_INFO());
                Assert::AreEqual(laserLight[lane], laserEmittance[lane], tolerance * laserLight[lane], L"the line",
                                 LINE_INFO());
                Assert::AreEqual(Half<Float>() * ambient[lane], context.ambient.data[lane], tolerance * ambient[lane],
                                 L"F11 at the ambient light's brightness", LINE_INFO());
                Assert::AreEqual(Two<Float>() * background[lane], shown.data[lane], tolerance * background[lane],
                                 L"the emission at the background's brightness", LINE_INFO());
            }
            Assert::IsTrue(context.clampWeights.data[3] < static_cast<Float>(0.1), L"the line clamped as white",
                           LINE_INFO());
            Assert::IsTrue(context.lineConcentration > static_cast<Float>(8), L"in one sub-sample", LINE_INFO());

            // the RGB glow's constant times its brightness; a lamp as a reflectance by its colour
            const auto* glowing =
                dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(objects[2]->getEmittanceShader());
            Assert::IsNotNull(glowing, L"a constant", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(glowing->getConstant()), static_cast<Float>(1e-6), L"its red, doubled",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), z(glowing->getConstant()), static_cast<Float>(1e-6),
                             L"its blue, doubled", LINE_INFO());
            const auto* diffusion =
                dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(objects[3]->getDiffusionShader());
            Assert::IsNotNull(diffusion, L"a constant", LINE_INFO());
            Assert::AreEqual(y(toLinearSRGB(neon.material.color)), y(diffusion->getConstant()),
                             static_cast<Float>(1e-6), L"neon's colour", LINE_INFO());

            // an RGB background times its brightness; the spectra no one holds free their indices (the laser keeps its)
            model.objects[0].material.color = Color::grey(One<Float>());
            model.ambient.color = Color::grey(One<Float>());
            model.background.color = Color::grey(Half<Float>());
            compiler.apply(model);
            const auto upsampled = scene.createSpectralContext(static_cast<Float>(382.5), bandwidth);
            const auto rgb =
                scene.getBackgroundShader()->sample(scene, raytracer::BackgroundQuery{OneY<Float4>(), upsampled});
            const auto white = upsampled.fromRGB(zeroW(One<Float4>()));
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(white.data[lane], rgb.data[lane], static_cast<Float>(1e-5), L"grey 0.5 times 2",
                                 LINE_INFO());
            }
            model.objects[0].material.color = Color::narrowBand(static_cast<Float>(589), Zero<Float>());
            compiler.apply(model);
            Assert::AreEqual(ASizeT{4}, scene.getColorSpectra().size(), L"a freed index reused", LINE_INFO());
        }

        TEST_METHOD(measuredAmbientBackgroundGroundAndReflectorTakeTheirSpectra)
        {
            // the ambient light, the background and a spot's reflector of a measured colour (0.25 at 400 nm to 0.81 at
            // 700 nm), then a sky's ground: their spectra at the contexts' wavelengths, not their colours upsampled
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            const auto tableOf = [](const Float last)
            {
                return std::make_shared<const SpectrumTable>(SpectrumTable{
                    {}, static_cast<Float>(400), static_cast<Float>(300),
                    std::vector<Float>{static_cast<Float>(0.25), last}
                });
            };
            const auto table = tableOf(static_cast<Float>(0.81));
            SceneModel model;
            model.ambient.color = Color::ofSpectrum(table);
            model.ambient.brightness = Two<Float>();
            model.background.color = Color::ofSpectrum(table);
            auto spot = spotLight();
            spot.spot.reflector = Color::ofSpectrum(table);
            model.lights.push_back(spot);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"D65 through it, shared", LINE_INFO());

            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const auto context = scene.createSpectralContext(static_cast<Float>(437), Bandwidth);
            const auto light = lightThrough(*table)->meanAt(context.wavelengths, Bandwidth);
            const auto reflectance = reflectanceSpectrum(*table)->meanAt(context.wavelengths, Bandwidth);
            const auto luminance = y(spectrumXYZ(*table));
            const auto background =
                scene.getBackgroundShader()->sample(scene, raytracer::BackgroundQuery{OneY<Float4>(), context});
            const auto hull = context.hullReflectanceOf(*scene.getLights().front()->spot);
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                const auto ambient = light[lane] * Two<Float>() / luminance;
                Assert::AreEqual(ambient, context.ambient.data[lane], static_cast<Float>(1e-5) * ambient,
                                 L"the ambient light at its brightness", LINE_INFO());
                Assert::AreEqual(light[lane], background.data[lane], static_cast<Float>(1e-6), L"the background",
                                 LINE_INFO());
                Assert::AreEqual(reflectance[lane], hull.data[lane], static_cast<Float>(1e-6), L"the reflector",
                                 LINE_INFO());
            }

            // RGB colours again: the spectrum's index goes to the next table
            model.ambient.color = Color::grey(One<Float>());
            model.background.color = Color::grey(Half<Float>());
            compiler.apply(model);
            const auto upsampled = scene.createSpectralContext(static_cast<Float>(437), Bandwidth);
            Assert::AreEqual(
                x1(upsampled.fromRGB(scene.getAmbientLight().value).data), x1(upsampled.ambient.data), L"RGB",
                LINE_INFO()
            );
            model.background.color = Color::ofSpectrum(tableOf(Half<Float>()));
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"its index reused", LINE_INFO());

            // a sky's ground by the table's means over the bands
            model.background.kind = BackgroundKind::Sky;
            model.background.ground = Color::ofSpectrum(table);
            compiler.apply(model);
            const auto* const sky = dynamic_cast<const raytracer::SkyShader*>(scene.environment());
            Assert::IsNotNull(sky, L"a sky", LINE_INFO());
            Assert::IsTrue(
                sky->getModel().albedo() == raytracer::SkyShader::groundAlbedo(*reflectanceSpectrum(*table)),
                L"the ground's albedo", LINE_INFO()
            );
        }

        TEST_METHOD(editedSpectraReuseTheIndicesTheyFree)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            const auto tableOf = [](const Float value)
            {
                return std::make_shared<const SpectrumTable>(SpectrumTable{
                    {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>{value, Half<Float>()}
                });
            };
            SceneModel model;
            ObjectModel matte;
            matte.form.kind = FormKind::Box;
            matte.material.color = Color::ofSpectrum(tableOf(static_cast<Float>(0.1)));
            model.objects.push_back(matte);
            model.objects.push_back(matte);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"one table", LINE_INFO());

            constexpr auto Bandwidth = static_cast<Float>(6.25);
            const auto hit = raytracer::FacetIntersection();
            for (auto edit = 1; edit <= 8; ++edit)
            {
                const auto table = tableOf(static_cast<Float>(0.1) * static_cast<Float>(edit + 1));
                model.objects[0].material.color = Color::ofSpectrum(table);
                compiler.apply(model);
                // the first object's new table beside the one the second holds, and the one it held before
                Assert::AreEqual(edit == 1 ? ASizeT{2} : ASizeT{3}, scene.getColorSpectra().size(), L"reused",
                                 LINE_INFO());
                const raytracer::SpectralContext context{
                    static_cast<Float>(437), raytracer::RGBS{}, scene.getLights(), Bandwidth, scene.getColorSpectra()
                };
                const auto means = reflectanceSpectrum(*table)->meanAt(context.wavelengths, Bandwidth);
                const auto held = reflectanceSpectrum(*tableOf(static_cast<Float>(0.1)))->meanAt(
                    context.wavelengths, Bandwidth
                );
                const auto& objects = scene.getSceneObjects();
                for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::AreEqual(means[lane], objects[0]->diffusionAt(hit, context).data[lane],
                                     static_cast<Float>(1e-6), L"the edited table", LINE_INFO());
                    Assert::AreEqual(held[lane], objects[1]->diffusionAt(hit, context).data[lane],
                                     static_cast<Float>(1e-6), L"the other's", LINE_INFO());
                }
            }

            // both on one table: the other one frees its index for the next new one
            model.objects[1].material.color = model.objects[0].material.color;
            compiler.apply(model);
            model.objects[0].material.color = Color::ofSpectrum(tableOf(static_cast<Float>(0.05)));
            model.objects[1].material.color = model.objects[0].material.color;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{3}, scene.getColorSpectra().size(), L"still three", LINE_INFO());
        }

        TEST_METHOD(spotLightsGlowFromTheirOpening)
        {
            for (const auto shutter : {SpotOutlineShape::Disc, SpotOutlineShape::Rectangle})
            {
                auto scene = makeScene();
                raytracer::Resources resources;
                SceneCompiler compiler{scene, resources};
                SceneModel model;
                model.lights.push_back(spotLight(SpotOutlineShape::Disc, shutter));
                compiler.apply(model);

                const auto& emitter = *scene.getSceneObjects().at(0);
                Assert::IsTrue(emitter.getEmittedLight() == scene.getLights()[0].get(), L"the spot's", LINE_INFO());
                Assert::AreEqual(ASizeT{0}, lightOfPassIndex(emitter.getPassIndex()).value_or(9), L"picked as the spot",
                                 LINE_INFO());
                const auto* form = emitter.getForm();
                Assert::IsTrue(shutter == SpotOutlineShape::Disc ? dynamic_cast<const raytracer::Disc*>(form) != nullptr
                                                                 : dynamic_cast<const raytracer::Box*>(form) != nullptr,
                               L"a disc or a flat box", LINE_INFO());

                // from the target up the axis, the opening at the shutter glows; it faces the target
                raytracer::FacetIntersection hit{};
                Assert::AreEqual(
                    Two<Float>(),
                    hitDistance(
                        emitter,
                        Float4(static_cast<Float>(0.03), Zero<Float>(), static_cast<Float>(0.02), One<Float>()),
                        OneY<Float4>(), hit
                    ),
                    static_cast<Float>(1e-4), L"at the shutter", LINE_INFO()
                );
                Assert::IsTrue(emitter.emitsAt(hit), L"glows", LINE_INFO());
                Assert::AreEqual(
                    NegativeOne<Float>(), y(hit.surfaceNormal), static_cast<Float>(1e-5), L"towards the target",
                    LINE_INFO()
                );
                // its back doesn't
                Assert::IsTrue(
                    hitDistance(
                        emitter,
                        Float4(static_cast<Float>(0.03), static_cast<Float>(4), static_cast<Float>(0.02), One<Float>()),
                        -OneY<Float4>(), hit
                    ) < static_cast<Float>(100),
                    L"the back", LINE_INFO()
                );
                Assert::IsFalse(emitter.emitsAt(hit), L"is black", LINE_INFO());

                const auto info = compiler.lightInfo(0);
                Assert::IsTrue(info.compiled, L"a glowing object", LINE_INFO());
                Assert::AreEqual(
                    static_cast<Float>(-0.1), info.boundsMin[0], static_cast<Float>(1e-4), L"the shutter's half size",
                    LINE_INFO()
                );
                Assert::AreEqual(
                    Two<Float>(), info.boundsMin[1], static_cast<Float>(1e-3), L"in the shutter's plane", LINE_INFO()
                );
            }
        }

        TEST_METHOD(spotHousingsLoftTheEmittersOutlineToTheShutters)
        {
            using Shape = SpotOutlineShape;
            const auto check = [](const LightModel& light, const auto isForm, const wchar_t* message, const bool glows = true)
            {
                auto scene = makeScene();
                raytracer::Resources resources;
                SceneCompiler compiler{scene, resources};
                SceneModel model;
                model.lights.push_back(light);
                compiler.apply(model);
                const auto& emitter = *scene.getSceneObjects().at(0);
                Assert::IsTrue(isForm(emitter.getForm()), message, LINE_INFO());

                // from the emitter's plane (2.2) to the shutter's (2), the shutter's reach across
                const auto info = compiler.lightInfo(0);
                Assert::AreEqual(Two<Float>(), info.boundsMin[1], static_cast<Float>(1e-3), message, LINE_INFO());
                Assert::AreEqual(
                    static_cast<Float>(2.2), info.boundsMax[1], static_cast<Float>(1e-3), message, LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(0.1), info.boundsMax[0], static_cast<Float>(1e-3), message, LINE_INFO()
                );

                // the opening glows (a point emitter's shows nothing to see), the housing's side doesn't
                raytracer::FacetIntersection hit{};
                Assert::AreEqual(
                    Two<Float>(),
                    hitDistance(
                        emitter,
                        Float4(static_cast<Float>(0.03), Zero<Float>(), static_cast<Float>(0.02), One<Float>()),
                        OneY<Float4>(), hit
                    ),
                    static_cast<Float>(1e-4), message, LINE_INFO()
                );
                Assert::AreEqual(glows, emitter.emitsAt(hit), message, LINE_INFO());
                Assert::IsTrue(
                    hitDistance(
                        emitter,
                        Float4(
                            static_cast<Float>(3), static_cast<Float>(2.15), static_cast<Float>(0.003), One<Float>()
                        ),
                        -OneX<Float4>(), hit
                    ) < static_cast<Float>(100),
                    message, LINE_INFO()
                );
                Assert::IsFalse(emitter.emitsAt(hit), message, LINE_INFO());
            };
            check(spotLight(Shape::Disc, Shape::Disc, true),
                  [](const raytracer::Form* form) { return dynamic_cast<const raytracer::CappedCone*>(form) != nullptr; },
                  L"discs: a capped cone");
            check(spotLight(Shape::Rectangle, Shape::Rectangle, true),
                  [](const raytracer::Form* form)
                  {
                      return dynamic_cast<const raytracer::TruncatedPyramid*>(form) != nullptr;
                  },
                  L"rectangles: a truncated pyramid");
            check(spotLight(Shape::Disc, Shape::Rectangle, true),
                  [](const raytracer::Form* form) { return dynamic_cast<const raytracer::Mesh*>(form) != nullptr; },
                  L"a disc and a rectangle: a loft mesh");
            auto point = spotLight(Shape::Disc, Shape::Disc, true);
            point.spot.emitter.radius = Zero<Float>();
            check(point,
                  [](const raytracer::Form* form) { return dynamic_cast<const raytracer::CappedCone*>(form) != nullptr; },
                  L"a point emitter: a cone from its center", false);
        }

        TEST_METHOD(tiltedShuttersAndBarnDoorsGiveTheHousingAMesh)
        {
            using Shape = SpotOutlineShape;
            for (const auto doors : {false, true})
            {
                auto light = spotLight(Shape::Disc, Shape::Disc, true);
                if (doors)
                {
                    // an opening 0.4 by 0.3, 0.1 in front of the shutter (below it: the spot aims down)
                    light.spot.barnDoors = SpotBarnDoorsModel{
                        Float2(static_cast<Float>(0.4), static_cast<Float>(0.3)), static_cast<Float>(0.1)
                    };
                }
                else
                {
                    light.spot.tilt = Float2(static_cast<Float>(25), Zero<Float>());
                }
                auto scene = makeScene();
                raytracer::Resources resources;
                SceneCompiler compiler{scene, resources};
                SceneModel model;
                model.lights.push_back(light);
                compiler.apply(model);
                const auto& emitter = *scene.getSceneObjects().at(0);
                Assert::IsTrue(dynamic_cast<const raytracer::Mesh*>(emitter.getForm()) != nullptr, L"a mesh",
                               LINE_INFO());
                const auto info = compiler.lightInfo(0);
                Assert::AreEqual(
                    static_cast<Float>(2.2), info.boundsMax[1], static_cast<Float>(1e-3), L"from the emitter's plane",
                    LINE_INFO()
                );
                // the opening's middle glows: where the shutter's plane crosses the axis
                raytracer::FacetIntersection hit{};
                Assert::AreEqual(
                    Two<Float>(),
                    hitDistance(
                        emitter, Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(0.001), One<Float>()),
                        OneY<Float4>(), hit
                    ),
                    static_cast<Float>(2e-3), L"the opening's middle", LINE_INFO()
                );
                Assert::IsTrue(emitter.emitsAt(hit), L"glows", LINE_INFO());
                if (doors)
                {
                    // the flaps reach 0.1 below the shutter, the opening 0.2 wide along u (x) there
                    Assert::AreEqual(
                        static_cast<Float>(1.9), info.boundsMin[1], static_cast<Float>(1e-3), L"to the barn doors",
                        LINE_INFO()
                    );
                    Assert::IsTrue(info.boundsMax[0] > static_cast<Float>(0.2), L"their opening's width", LINE_INFO());
                }
                else
                {
                    // the tilted top reaches below the shutter's center on one side, above it on the other
                    Assert::IsTrue(info.boundsMin[1] < static_cast<Float>(1.97), L"tilted down", LINE_INFO());
                }
            }
        }

        TEST_METHOD(spotGobosComeFromTheDataDirectory)
        {
            // data/gobos next to data/scenes, read from the working directory as the app has it
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.lights.push_back(spotLight());
            model.lights.back().spot.gobo = SpotGoboModel{"window", GoboPlane::Gate, Zero<Float>()};
            model.lights.push_back(spotLight());
            model.lights.back().name = "missing";
            model.lights.back().spot.gobo = SpotGoboModel{"no such gobo", GoboPlane::Gate, Zero<Float>()};
            compiler.apply(model);
            std::filesystem::current_path(previous);
            const auto& lights = scene.getLights();
            Assert::IsTrue(lights.at(0)->spot->gobo != nullptr, L"the window", LINE_INFO());
            Assert::IsTrue(lights.at(0)->spot->gobo == resources.getGobo("window"), L"loaded once", LINE_INFO());
            Assert::IsTrue(lights.at(1)->spot->gobo == nullptr, L"none where it doesn't load", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(0).gobo == lights.at(0)->spot->gobo, L"published", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(1).gobo == nullptr, L"none to publish", LINE_INFO());
        }

        TEST_METHOD(environmentImagesLightTheSceneByTheirBrightness)
        {
            // the generated sky of data/textures (a scene-linear .hdr, the sun at 35 degrees) lights a white surface
            // facing up to 1.09 (its generator's sum over its texels); turned about the vertical the same, twice as
            // bright twice that, upside down only by its ground's light
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.background.kind = BackgroundKind::Environment;
            model.background.texture = "sunny_sky.hdr";
            model.background.projection = raytracer::EnvironmentProjection::LatitudeLongitude;
            const auto lightOf = [&](const Float3& rotation, const Float brightness)
            {
                model.background.rotation = rotation;
                model.background.brightness = brightness;
                compiler.apply(model);
                return compiler.environmentLight();
            };
            const auto light = lightOf(Zero<Float3>(), One<Float>());
            const auto turned = lightOf(Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>()), One<Float>());
            const auto brighter = lightOf(Zero<Float3>(), Two<Float>());
            const auto upsideDown = lightOf(Float3(static_cast<Float>(180), Zero<Float>(), Zero<Float>()), One<Float>());
            Assert::IsNotNull(scene.environment(), L"an environment", LINE_INFO());
            model.background.texture = "no such sky.hdr";
            compiler.apply(model);
            const auto missing = compiler.environmentLight();
            std::filesystem::current_path(previous);
            Assert::AreEqual(static_cast<Float>(1.09), light, static_cast<Float>(0.03), L"the sky's light", LINE_INFO());
            Assert::AreEqual(light, turned, static_cast<Float>(1e-3) * light, L"turned about the vertical", LINE_INFO());
            Assert::AreEqual(Two<Float>() * light, brighter, static_cast<Float>(1e-5) * light, L"brighter", LINE_INFO());
            Assert::IsTrue(upsideDown < static_cast<Float>(0.3) * light, L"the ground's light", LINE_INFO());
            Assert::IsNull(scene.environment(), L"black where the image doesn't load", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), missing, L"no light", LINE_INFO());
        }

        TEST_METHOD(aBackgroundsPortalsBecomeTheScenes)
        {
            // each rectangle's middle, its edges along the turned x and y axes and half its sizes: unturned it faces
            // +z, turned 90 degrees about y +x. A colour has none, and at most 32 count
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.background.kind = BackgroundKind::Sky;
            PortalModel back;
            back.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(-3));
            back.size = Float2(static_cast<Float>(4), Two<Float>());
            PortalModel left;
            left.position = Float3(static_cast<Float>(-4), Two<Float>(), Zero<Float>());
            left.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            left.size = Float2(static_cast<Float>(6), static_cast<Float>(3));
            model.background.portals = {back, left};
            compiler.apply(model);
            const auto& portals = scene.getEnvironmentPortals();
            Assert::AreEqual(Two<ASizeT>(), portals.size(), L"both", LINE_INFO());
            const auto tolerance = static_cast<Float>(1e-6);
            const auto assertPortal = [&](const ASizeT index, const Float3& center, const Float3& normal,
                                          const Float3& axisU, const Float2& halfSize, const wchar_t* const name)
            {
                const auto matches = [&](const Float3& expected, const Float3& actual)
                {
                    return allTrue(abs(expected - actual) <= Float3(tolerance));
                };
                Assert::IsTrue(
                    matches(center, Float3(portals.centerX[index], portals.centerY[index], portals.centerZ[index])),
                    name, LINE_INFO()
                );
                Assert::IsTrue(
                    matches(normal, Float3(portals.normalX[index], portals.normalY[index], portals.normalZ[index])),
                    name, LINE_INFO()
                );
                Assert::IsTrue(
                    matches(axisU, Float3(portals.axisUX[index], portals.axisUY[index], portals.axisUZ[index])), name,
                    LINE_INFO()
                );
                Assert::AreEqual(x(halfSize), portals.halfWidths[index], tolerance, name, LINE_INFO());
                Assert::AreEqual(y(halfSize), portals.halfHeights[index], tolerance, name, LINE_INFO());
            };
            assertPortal(
                0, back.position, OneZ<Float3>(), OneX<Float3>(), Float2(Two<Float>(), One<Float>()),
                L"unturned: facing +z"
            );
            assertPortal(
                1, left.position, OneX<Float3>(), -OneZ<Float3>(),
                Float2(static_cast<Float>(3), static_cast<Float>(1.5)), L"turned about y: facing +x"
            );

            // a point of the room sees them, one behind the back wall only the side wall's
            const auto inside = raytracer::PortalView(portals, OneW<Float4>(), OneY<Float4>());
            Assert::IsTrue(inside.share() > Zero<Float>(), L"seen from the room", LINE_INFO());
            Assert::IsTrue(
                inside.density(normalize3(Float4(One<Float>(), Two<Float>(), static_cast<Float>(-3), Zero<Float>())))
                    > Zero<Float>(),
                L"towards the back portal", LINE_INFO()
            );
            const auto behindTheHouse =
                Float4(static_cast<Float>(-9), Zero<Float>(), static_cast<Float>(-5), One<Float>());
            Assert::AreEqual(
                Zero<Float>(), raytracer::PortalView(portals, behindTheHouse, OneY<Float4>()).share(),
                L"behind both", LINE_INFO()
            );

            model.background.portals.assign(40, back);
            compiler.apply(model);
            Assert::AreEqual(
                raytracer::EnvironmentPortals::MaxPortals, scene.getEnvironmentPortals().size(), L"at most 32",
                LINE_INFO()
            );
            model.background.kind = BackgroundKind::Color;
            compiler.apply(model);
            Assert::IsTrue(scene.getEnvironmentPortals().empty(), L"a colour has none", LINE_INFO());
            model.background.environmentLight = true;
            model.background.color = Color::grey(One<Float>());
            compiler.apply(model);
            Assert::IsFalse(scene.getEnvironmentPortals().empty(), L"one that lights as they do has", LINE_INFO());
        }

        TEST_METHOD(aColourLightsAsAnEnvironmentWhereItSaysSo)
        {
            // an RGB colour and a lamp's, at the colour's luminance times the brightness; off, only what rays see
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.background.color = Color::grey(Half<Float>());
            model.background.brightness = static_cast<Float>(3);
            compiler.apply(model);
            Assert::IsNull(scene.environment(), L"a colour", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), compiler.environmentLight(), L"no environment's light", LINE_INFO());
            const auto context = scene.createSpectralContext(static_cast<Float>(437), static_cast<Float>(6.25));
            const raytracer::BackgroundQuery query{OneY<Float4>(), context};
            const auto shown = scene.getBackgroundShader()->sample(scene, query);

            model.background.environmentLight = true;
            compiler.apply(model);
            Assert::IsNotNull(scene.environment(), L"an environment light", LINE_INFO());
            Assert::AreEqual(
                OneHalf<Float>(), compiler.environmentLight(), static_cast<Float>(2e-3), L"its light", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(shown.data == scene.getBackgroundShader()->sample(scene, query).data), L"shown as before",
                LINE_INFO()
            );
            model.background.color = Color::ofLamp(raytracer::spectral::Lamp::F11);
            compiler.apply(model);
            Assert::AreEqual(
                static_cast<Float>(3), compiler.environmentLight(), static_cast<Float>(0.02), L"a lamp's", LINE_INFO()
            );
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"its spectrum", LINE_INFO());
            model.background.environmentLight = false;
            compiler.apply(model);
            Assert::IsNull(scene.environment(), L"off again", LINE_INFO());
        }

        TEST_METHOD(theAmbientLightFollowsTheBackground)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            // (its own colour and brightness don't count)
            model.ambient = {Color::grey(One<Float>()), static_cast<Float>(7), Half<Float>()};
            model.background.color = Color::linearSRGB(One<Float>(), Half<Float>(), Zero<Float>());
            model.background.brightness = Two<Float>();
            compiler.apply(model);
            const auto tolerance = static_cast<Float>(1e-5);
            const auto assertAmbient = [&](const Float4& expected, const Float allowed, const wchar_t* const name)
            {
                const auto actual = scene.getAmbientLight().value;
                Assert::AreEqual(x(expected), x(actual), allowed, name, LINE_INFO());
                Assert::AreEqual(y(expected), y(actual), allowed, name, LINE_INFO());
                Assert::AreEqual(z(expected), z(actual), allowed, name, LINE_INFO());
            };
            assertAmbient(
                Float4(One<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>()), tolerance, L"half of the colour"
            );
            Assert::AreEqual(
                static_cast<Float>(0.2126 + 0.5 * 0.7152), compiler.ambientLight(), static_cast<Float>(1e-4),
                L"published", LINE_INFO()
            );

            // the background alone edited: the ambient light goes along
            model.background.brightness = static_cast<Float>(4);
            compiler.apply(model);
            assertAmbient(Float4(Two<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()), tolerance, L"brighter");

            // a lamp's spectrum, shared with the background
            model.background.color = Color::ofLamp(raytracer::spectral::Lamp::F11);
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, scene.getColorSpectra().size(), L"one spectrum", LINE_INFO());
            const auto context = scene.createSpectralContext(static_cast<Float>(437), static_cast<Float>(6.25));
            const auto shown = scene.getBackgroundShader()
                                    ->sample(scene, raytracer::BackgroundQuery{OneY<Float4>(), context})
                                    .data;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto expected = Half<Float>() * shown[lane];
                Assert::AreEqual(
                    expected, context.ambient.data[lane], static_cast<Float>(1e-4) * (expected + One<Float>()),
                    L"its lines", LINE_INFO()
                );
            }

            // an image's and a sky's mean, the sky's with its sun: as the background has it, by the hour
            model.background.kind = BackgroundKind::Environment;
            model.background.texture = "sunny_sky.hdr";
            model.background.projection = raytracer::EnvironmentProjection::LatitudeLongitude;
            model.background.brightness = One<Float>();
            compiler.apply(model);
            const auto image = scene.environment()->meanRGB();
            Assert::IsTrue(y(image) > static_cast<Float>(0.05), L"the image's mean", LINE_INFO());
            assertAmbient(Half<Float4>() * image, tolerance * static_cast<Float>(10), L"half of the image's mean");
            model.background.kind = BackgroundKind::Sky;
            model.background.time = static_cast<Float>(12);
            compiler.apply(model);
            const auto noon = compiler.ambientLight();
            assertAmbient(
                Half<Float4>() * scene.environment()->meanRGB(), tolerance * static_cast<Float>(10),
                L"half of the sky's"
            );
            model.background.time = static_cast<Float>(5);
            compiler.apply(model);
            // (a low sun still sends about a fifth to a third of the noon's light to a surface facing it)
            Assert::IsTrue(compiler.ambientLight() < Half<Float>() * noon, L"less light in the morning", LINE_INFO());

            // an image that doesn't load is black; the ambient light's own values again
            model.background.kind = BackgroundKind::Environment;
            model.background.texture = "no such sky.hdr";
            compiler.apply(model);
            std::filesystem::current_path(previous);
            assertAmbient(Zero<Float4>(), Zero<Float>(), L"black");
            model.ambient.backgroundShare.reset();
            compiler.apply(model);
            assertAmbient(Float4(static_cast<Float>(7)), static_cast<Float>(1e-4), L"its own");
        }

        TEST_METHOD(theModelsFogsBecomeTheScenes)
        {
            // each value where the raytracer takes it (whole sizes halved, degrees as axes, colours linear), an edit
            // alone changes them, one without fog leaves none
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            compiler.apply(model);
            Assert::IsNull(scene.getFog(), L"none", LINE_INFO());

            FogModel mist;
            mist.distance = static_cast<Float>(12);
            mist.anisotropy = static_cast<Float>(0.4);
            mist.falloffHeight = Half<Float>();
            mist.baseHeight = NegativeOne<Float>();
            FogModel steam;
            steam.distance = Two<Float>();
            steam.color = Color::linearSRGB(static_cast<Float>(0.8), static_cast<Float>(0.6), static_cast<Float>(0.4));
            steam.shape = raytracer::FogShape::Ellipsoid;
            steam.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            steam.rotation = Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>());
            steam.size = Float3(Two<Float>(), static_cast<Float>(4), static_cast<Float>(6));
            steam.softness = static_cast<Float>(0.7);
            steam.wisps = Half<Float>();
            steam.wispSize = static_cast<Float>(0.3);
            steam.wispSeed = 9;
            model.fogs = {mist, steam};
            compiler.apply(model);
            const auto* const fog = scene.getFog();
            Assert::IsNotNull(fog, L"fog", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), fog->count(), L"both", LINE_INFO());
            const auto& first = fog->volume(0);
            Assert::IsTrue(first.shape == raytracer::FogShape::Everywhere, L"everywhere", LINE_INFO());
            Assert::AreEqual(mist.distance, first.distance, L"distance", LINE_INFO());
            Assert::AreEqual(mist.anisotropy, first.anisotropy, L"anisotropy", LINE_INFO());
            Assert::AreEqual(mist.falloffHeight, first.falloffHeight, L"falloff height", LINE_INFO());
            Assert::AreEqual(mist.baseHeight, first.baseHeight, L"base height", LINE_INFO());
            const auto& second = fog->volume(1);
            const auto tolerance = static_cast<Float>(1e-5);
            const auto matches = [&](const Float4& expected, const Float4& actual)
            {
                return allTrue(abs(zeroW(expected - actual)) <= Float4(tolerance));
            };
            Assert::IsTrue(second.shape == raytracer::FogShape::Ellipsoid, L"an ellipsoid", LINE_INFO());
            Assert::IsTrue(matches(convert<Float4>(steam.position), second.center), L"middle", LINE_INFO());
            Assert::IsTrue(
                matches(Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()), second.halfExtents),
                L"half its sizes", LINE_INFO()
            );
            // turned about y by 90 degrees its x axis points along -z
            Assert::IsTrue(matches(-OneZ<Float4>(), second.orientation * OneX<Float4>()), L"turned", LINE_INFO());
            Assert::IsTrue(
                matches(
                    Float4(static_cast<Float>(0.8), static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>()),
                    second.albedo
                ),
                L"its colour", LINE_INFO()
            );
            Assert::AreEqual(steam.softness, second.softness, L"softness", LINE_INFO());
            Assert::AreEqual(steam.wisps, second.wisps, L"wisps", LINE_INFO());
            Assert::AreEqual(steam.wispSize, second.wispSize, L"their size", LINE_INFO());
            Assert::AreEqual(UInt_32{9}, second.wispSeed, L"their seed", LINE_INFO());

            model.fogs[0].distance = static_cast<Float>(5);
            compiler.apply(model);
            Assert::AreEqual(static_cast<Float>(5), scene.getFog()->volume(0).distance, L"edited", LINE_INFO());
            // a structural change builds the scene anew, with its fogs
            model.lights.emplace_back();
            compiler.apply(model);
            Assert::AreEqual(Two<ASizeT>(), scene.getFog()->count(), L"rebuilt", LINE_INFO());
            model.fogs.assign(12, mist);
            compiler.apply(model);
            Assert::AreEqual(raytracer::Fog::MaxVolumes, scene.getFog()->count(), L"at most 8", LINE_INFO());
            model.fogs.clear();
            compiler.apply(model);
            Assert::IsNull(scene.getFog(), L"none again", LINE_INFO());
        }

        // Glowing objects give the fog their light, while there is any; the glow follows the object
        TEST_METHOD(glowingObjectsLightTheFog)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            ObjectModel ember;
            ember.form = FormModel::of(FormKind::Sphere);
            ember.material.type = MaterialType::Emissive;
            ember.material.brightness = Two<Float>();
            ObjectModel stone;
            stone.form = FormModel::of(FormKind::Box);
            stone.placement.translation = Float3(static_cast<Float>(5));
            model.objects = {ember, stone};
            compiler.apply(model);
            Assert::IsTrue(scene.getGlows().empty(), L"no fog", LINE_INFO());

            model.fogs.emplace_back();
            compiler.apply(model);
            Assert::AreEqual(One<ASizeT>(), scene.getGlows().size(), L"the ember", LINE_INFO());
            model.objects[0].placement.translation = Float3(static_cast<Float>(2));
            compiler.apply(model);
            Assert::AreEqual(Two<Float>(), x(scene.getGlows().front()->position), L"moved", LINE_INFO());
            model.objects[0].material.brightness = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(scene.getGlows().empty(), L"dark", LINE_INFO());
            model.objects[0].material.brightness = One<Float>();
            model.objects.push_back(ember);
            compiler.apply(model);
            Assert::AreEqual(Two<ASizeT>(), scene.getGlows().size(), L"both, rebuilt", LINE_INFO());
            model.fogs.clear();
            compiler.apply(model);
            Assert::IsTrue(scene.getGlows().empty(), L"no fog again", LINE_INFO());
        }

        // The bounds that the UI outlines, and a form's depths where its edge is soft, kept while the form stays
        TEST_METHOD(tellsTheFogsBoundsAndKeepsTheirForms)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            FogModel ring;
            ring.shape = raytracer::FogShape::Form;
            ring.form = FormModel::of(FormKind::Torus);
            ring.position = OneX<Float3>();
            ring.softness = Half<Float>();
            model.fogs = {FogModel{}, ring};
            compiler.apply(model);
            const auto infos = compiler.fogInfos();
            Assert::AreEqual(Two<ASizeT>(), infos.size(), L"both", LINE_INFO());
            Assert::IsTrue(infos[0].compiled && infos[0].infinite, L"everywhere", LINE_INFO());
            Assert::IsTrue(infos[1].compiled && !infos[1].infinite, L"the ring", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x(infos[1].boundsMin), static_cast<Float>(1e-3), L"from", LINE_INFO());
            Assert::AreEqual(Two<Float>(), x(infos[1].boundsMax), static_cast<Float>(1e-3), L"to", LINE_INFO());

            const auto depth = scene.getFog()->volume(1).formDepth;
            Assert::IsTrue(scene.getFog()->volume(1).isSoftEdged() && depth, L"soft", LINE_INFO());
            model.fogs[1].position = OneY<Float3>();
            compiler.apply(model);
            Assert::IsTrue(scene.getFog()->volume(1).formDepth == depth, L"kept", LINE_INFO());
            model.fogs[1].softness = Zero<Float>();
            compiler.apply(model);
            Assert::IsFalse(scene.getFog()->volume(1).isSoftEdged(), L"hard", LINE_INFO());
        }

        TEST_METHOD(aFogsFormIsCompiledInItsPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            FogModel hollow;
            hollow.distance = Two<Float>();
            hollow.shape = raytracer::FogShape::Form;
            hollow.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            hollow.form = FormModel::of(FormKind::CSG);
            hollow.form.operands = {FormOperandModel{FormModel::of(FormKind::Box), {}},
                                    FormOperandModel{FormModel::of(FormKind::Sphere), {}}};
            hollow.form.operands[1].placement.scale = Float3(Half<Float>());
            hollow.scale = Float3(static_cast<Float>(3), One<Float>(), One<Float>());
            model.fogs = {hollow};
            compiler.apply(model);
            const auto passed = [&scene](const Float3& from, const Float3& direction)
            {
                return static_cast<double>(scene.getFog()->transmittance(
                    primitives::Ray(convert<Float4>(from, One<Float>()), convert<Float4>(direction, Zero<Float>())),
                    static_cast<Float>(100)
                ));
            };
            // along x through the box, 6 long, and the ball in it, 3 long; along y the box is 2 and the ball 1 high
            const auto left = Float3(static_cast<Float>(-9), Two<Float>(), Zero<Float>());
            Assert::AreEqual(std::exp(-1.5), passed(left, OneX<Float3>()), 1e-4, L"along x", LINE_INFO());
            Assert::AreEqual(std::exp(-0.5), passed(Zero<Float3>(), OneY<Float3>()), 1e-4, L"along y", LINE_INFO());

            // a closed mesh fitted to its size
            model.fogs[0].form = FormModel::of(FormKind::Mesh);
            model.fogs[0].form.mesh = "cube";
            model.fogs[0].form.fit = Two<Float>();
            model.fogs[0].scale = One<Float3>();
            compiler.apply(model);
            Assert::AreEqual(std::exp(-1.0), passed(Zero<Float3>(), OneY<Float3>()), 1e-4, L"a cube", LINE_INFO());

            // what is no solid holds none: a mesh that isn't closed or isn't there
            for (const auto* const mesh : {"plane", "no such mesh"})
            {
                model.fogs[0].form.mesh = mesh;
                compiler.apply(model);
                Assert::IsTrue(
                    scene.getFog() == nullptr || scene.getFog()->count() == Zero<ASizeT>(), L"no fog", LINE_INFO()
                );
            }
        }

        TEST_METHOD(aFogOfAMeasuredColourTakesItsSpectrum)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            FogModel fog;
            fog.color = Color::ofSpectrum(std::make_shared<const SpectrumTable>(SpectrumTable{
                {}, static_cast<Float>(380), static_cast<Float>(400),
                std::vector{static_cast<Float>(0.2), static_cast<Float>(0.9)}
            }));
            model.fogs = {fog};
            compiler.apply(model);
            const auto spectrum = scene.getFog()->volume(0).albedoSpectrum;
            Assert::IsTrue(spectrum != raytracer::FogVolume::NoSpectrum, L"its spectrum", LINE_INFO());
            model.fogs[0].color = Color{};
            compiler.apply(model);
            Assert::IsTrue(
                scene.getFog()->volume(0).albedoSpectrum == raytracer::FogVolume::NoSpectrum, L"white has none",
                LINE_INFO()
            );
        }

        TEST_METHOD(aSkyLightsTheSceneWithItsSun)
        {
            // the sun after the model's lights, a directional light that shows its disc, where the place and the time
            // put it
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel point;
            point.name = "point";
            model.lights.push_back(point);
            model.background.kind = BackgroundKind::Sky;
            model.background.latitude = static_cast<Float>(48);
            model.background.day = static_cast<Float>(96);
            model.background.time = static_cast<Float>(9.75);
            compiler.apply(model);
            const auto& lights = scene.getLights();
            Assert::AreEqual(Two<ASizeT>(), lights.size(), L"the point light and the sun", LINE_INFO());
            const auto* const sun = lights.back().get();
            Assert::IsTrue(sun->isDirectional() && sun->showsDisc, L"the sun", LINE_INFO());
            const auto perDegree = Pi<Float>() / static_cast<Float>(180);
            const auto position = sunPosition(
                model.background.latitude, model.background.day, model.background.time, model.background.axialTilt
            );
            const auto elevation = position.elevation * perDegree;
            const auto azimuth = position.azimuth * perDegree;
            const auto tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(std::sin(elevation), y(sun->direction), tolerance, L"its elevation", LINE_INFO());
            Assert::AreEqual(
                std::sin(azimuth) * std::cos(elevation), x(sun->direction), tolerance, L"east towards +x", LINE_INFO()
            );
            Assert::AreEqual(
                -std::cos(azimuth) * std::cos(elevation), z(sun->direction), tolerance, L"north towards -z",
                LINE_INFO()
            );
            const auto morning = compiler.environmentLight();
            Assert::IsTrue(morning > Zero<Float>(), L"it lights", LINE_INFO());
            const auto* const sky = dynamic_cast<const raytracer::SkyShader*>(scene.environment());
            Assert::IsNotNull(sky, L"a sky", LINE_INFO());
            const auto* const morningModel = &sky->getModel();

            // north turned and brightened in place: the same sun turned about the vertical, the same model
            model.background.north = static_cast<Float>(90);
            model.background.brightness = Two<Float>();
            compiler.apply(model);
            Assert::IsTrue(sun == scene.getLights().back().get(), L"the sun in place", LINE_INFO());
            Assert::AreEqual(
                std::cos(azimuth) * std::cos(elevation), x(sun->direction), tolerance, L"turned", LINE_INFO()
            );
            Assert::AreEqual(
                std::sin(azimuth) * std::cos(elevation), z(sun->direction), tolerance, L"turned", LINE_INFO()
            );
            Assert::AreEqual(
                Two<Float>() * morning, compiler.environmentLight(), static_cast<Float>(1e-4) * morning, L"twice",
                LINE_INFO()
            );
            const auto* const turned = dynamic_cast<const raytracer::SkyShader*>(scene.environment());
            Assert::IsTrue(morningModel == &turned->getModel(), L"the model shared", LINE_INFO());

            // noon: the sun higher, more light
            model.background.time = static_cast<Float>(12);
            compiler.apply(model);
            Assert::IsTrue(y(sun->direction) > std::sin(elevation), L"higher", LINE_INFO());
            Assert::IsTrue(compiler.environmentLight() > Two<Float>() * morning, L"brighter", LINE_INFO());

            // midnight: the sun down and off, the sky dark
            model.background.time = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(sun == scene.getLights().back().get(), L"the sun in place", LINE_INFO());
            Assert::IsTrue(y(sun->direction) < Zero<Float>(), L"below the horizon", LINE_INFO());
            Assert::IsTrue(!sun->showsDisc && sun->intensity == Zero<Float>(), L"off", LINE_INFO());
            Assert::IsTrue(compiler.environmentLight() < static_cast<Float>(2e-8), L"dark but for the airglow",
                           LINE_INFO());
            model.background.airglow = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(compiler.environmentLight() < static_cast<Float>(1e-10), L"dark", LINE_INFO());

            // a colour: no sun
            model.background.kind = BackgroundKind::Color;
            compiler.apply(model);
            Assert::AreEqual(One<ASizeT>(), scene.getLights().size(), L"the point light alone", LINE_INFO());
            Assert::IsNull(scene.environment(), L"no environment", LINE_INFO());
        }

        // Space: stars alone, no sun and no light that shadow rays look for, unless the sky says so. The stars turn and
        // brighten in place, by the field that they have; air brings the sun
        TEST_METHOD(aSkyWithoutAirShowsItsStarsAlone)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel point;
            point.name = "point";
            model.lights.push_back(point);
            model.background.kind = BackgroundKind::Sky;
            model.background.time = static_cast<Float>(12);
            model.background.air = false;
            model.background.sun.brightness = Zero<Float>();
            model.background.stars.emplace();
            model.ambient.backgroundShare = One<Float>();
            compiler.apply(model);
            const auto shown = [&]
            {
                return dynamic_cast<const raytracer::SpaceShader*>(scene.getBackgroundShader());
            };
            Assert::AreEqual(One<ASizeT>(), scene.getLights().size(), L"no sun", LINE_INFO());
            Assert::IsNull(scene.environment(), L"no light", LINE_INFO());
            Assert::IsNotNull(shown(), L"stars", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), compiler.environmentLight(), L"nor its light", LINE_INFO());
            const auto starLight = compiler.starLight();
            Assert::IsTrue(starLight > Zero<Float>(), L"their light", LINE_INFO());
            Assert::AreEqual(
                starLight, compiler.ambientLight(), static_cast<Float>(1e-3) * starLight, L"the ambient light's",
                LINE_INFO()
            );
            const auto field = shown()->getHeavens().getStars()->getField();

            // turned and brightened, by the sky and by the stars
            model.background.time = static_cast<Float>(15);
            model.background.brightness = Two<Float>();
            model.background.stars->brightness = static_cast<Float>(3);
            compiler.apply(model);
            Assert::IsTrue(field == shown()->getHeavens().getStars()->getField(), L"the field kept", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(6) * starLight, compiler.starLight(), static_cast<Float>(1e-3) * starLight,
                L"6 times as bright", LINE_INFO()
            );
            model.background.stars->seed = 2;
            compiler.apply(model);
            Assert::IsFalse(field == shown()->getHeavens().getStars()->getField(), L"others", LINE_INFO());

            // as an environment light, with portals
            model.background.environmentLight = true;
            model.background.portals.emplace_back();
            compiler.apply(model);
            Assert::IsNotNull(scene.environment(), L"a light", LINE_INFO());
            Assert::IsTrue(scene.getBackgroundShader()->showsPoints(), L"with its stars", LINE_INFO());
            Assert::AreEqual(One<ASizeT>(), scene.getEnvironmentPortals().size(), L"its portal", LINE_INFO());
            Assert::AreEqual(
                compiler.starLight(), compiler.environmentLight(), static_cast<Float>(1e-3) * compiler.starLight(),
                L"as bright", LINE_INFO()
            );

            // the same stars behind the air, and the sun
            const auto withoutAir = compiler.starLight();
            model.background.air = true;
            model.background.sun.brightness = One<Float>();
            compiler.apply(model);
            Assert::AreEqual(Two<ASizeT>(), scene.getLights().size(), L"the sun", LINE_INFO());
            const auto* const sky = dynamic_cast<const raytracer::SkyShader*>(scene.environment());
            Assert::IsNotNull(sky, L"a sky", LINE_INFO());
            Assert::IsTrue(sky->getHeavens().getStars().has_value(), L"its stars", LINE_INFO());
            Assert::AreEqual(withoutAir, compiler.starLight(), L"as bright before the air", LINE_INFO());

            // neither: black
            model.background.air = false;
            model.background.sun.brightness = Zero<Float>();
            model.background.environmentLight = false;
            model.background.stars.reset();
            compiler.apply(model);
            Assert::AreEqual(One<ASizeT>(), scene.getLights().size(), L"no sun", LINE_INFO());
            Assert::IsNull(shown(), L"no stars", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), compiler.starLight(), L"no light", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), compiler.ambientLight(), L"nor ambient light", LINE_INFO());
        }

        // Clouds come and go in place; the wind carries them on with the time, and their noises stay
        TEST_METHOD(aSkysCloudsShadeItsSun)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.background.kind = BackgroundKind::Sky;
            model.background.time = static_cast<Float>(12);
            model.ambient.backgroundShare = One<Float>();
            compiler.apply(model);
            const auto shown = [&] { return dynamic_cast<const raytracer::CloudedSkyShader*>(scene.environment()); };
            const auto& sun = *scene.getLights().front();
            Assert::IsTrue(!shown() && !sun.shade, L"a clear sky", LINE_INFO());
            Assert::AreEqual(One<Float>(), compiler.throughClouds(), L"all its light", LINE_INFO());
            const auto clearLight = compiler.environmentLight();
            const auto clearAmbient = compiler.ambientLight();

            model.background.clouds.emplace_back();
            compiler.apply(model);
            Assert::IsNotNull(shown(), L"clouds", LINE_INFO());
            Assert::IsTrue(&sun == scene.getLights().front().get() && sun.shade, L"in place", LINE_INFO());
            const auto passed = compiler.throughClouds();
            Assert::IsTrue(passed > Zero<Float>() && passed < One<Float>(), L"a part of it", LINE_INFO());
            Assert::AreEqual(sun.shade->mean(), passed, L"the sun's", LINE_INFO());
            Assert::IsTrue(compiler.environmentLight() != clearLight, L"another day", LINE_INFO());
            Assert::IsTrue(compiler.ambientLight() != clearAmbient, L"another ambient light", LINE_INFO());
            const auto layer = shown()->getClouds().getLayers().front();

            // what leaves the sky as it is keeps them
            model.background.portals.emplace_back();
            compiler.apply(model);
            Assert::IsTrue(layer == shown()->getClouds().getLayers().front(), L"kept", LINE_INFO());

            model.background.time = static_cast<Float>(13);
            compiler.apply(model);
            const auto later = shown()->getClouds().getLayers().front();
            Assert::AreEqual(
                static_cast<Float>(8 * 13 * 3600), later->getParameters().drift, L"carried on", LINE_INFO()
            );
            Assert::IsTrue(layer->getNoises() == later->getNoises(), L"their noises kept", LINE_INFO());

            // a scene of another size takes other shades
            const auto before = sun.shade;
            model.heat.unitsPerMeter = static_cast<Float>(0.01);
            compiler.apply(model);
            Assert::IsFalse(before == sun.shade, L"another size", LINE_INFO());

            // a cover of nothing is a clear sky; without air there are none
            model.background.clouds.front().cover = Zero<Float>();
            compiler.apply(model);
            Assert::IsTrue(!shown() && scene.environment() && !sun.shade, L"none left", LINE_INFO());
            model.background.clouds.front().cover = Half<Float>();
            model.background.air = false;
            compiler.apply(model);
            Assert::IsTrue(!shown() && !scene.getLights().front()->shade, L"space", LINE_INFO());
            Assert::AreEqual(One<Float>(), compiler.throughClouds(), L"nothing before it", LINE_INFO());
        }

        // The wind blows from where it is said to come, against north; the thermal camera sees them
        TEST_METHOD(cloudsTakeTheWind)
        {
            BackgroundModel background;
            background.kind = BackgroundKind::Sky;
            background.time = One<Float>();
            CloudsModel clouds;
            clouds.windSpeed = static_cast<Float>(10);
            const auto windOf = [&] { return compileClouds(clouds, background); };
            const auto assertWind = [&](const double alongX, const double alongZ)
            {
                const auto parameters = windOf();
                Assert::AreEqual(static_cast<Float>(alongX), x(parameters.wind), static_cast<Float>(1e-5), L"x",
                                 LINE_INFO());
                Assert::AreEqual(static_cast<Float>(alongZ), y(parameters.wind), static_cast<Float>(1e-5), L"z",
                                 LINE_INFO());
            };
            // from the west towards the east: +x with north towards -z
            assertWind(1.0, 0.0);
            clouds.windDirection = Zero<Float>();
            assertWind(0.0, 1.0);
            background.north = static_cast<Float>(90);
            assertWind(-1.0, 0.0);
            Assert::AreEqual(static_cast<Float>(36000), windOf().drift, L"an hour of it", LINE_INFO());

            // a thermal camera sees them, and what warms the ground knows of them
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.background = background;
            compiler.apply(model);
            Assert::IsTrue(!scene.getHeatSurroundings().clouds, L"none", LINE_INFO());
            model.background.clouds = {clouds};
            compiler.apply(model);
            Assert::IsTrue(scene.getHeatSurroundings().clouds != nullptr, L"some", LINE_INFO());
        }

        // The sky's suns, moons and planets are the scene's last lights: they move in place, one more rebuilds
        TEST_METHOD(aSkysSunsAndMoonsAreTheLastLights)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.lights.emplace_back().name = "point";
            auto& background = model.background;
            background.kind = BackgroundKind::Sky;
            background.time = static_cast<Float>(12);
            SunModel dwarf;
            dwarf.temperature = static_cast<Float>(3600);
            dwarf.orbit.distance = static_cast<Float>(3e7);
            dwarf.orbit.period = static_cast<Float>(40);
            background.suns.push_back(dwarf);
            background.bodies.emplace_back();
            for (const auto air : {true, false})
            {
                background.air = air;
                background.time = static_cast<Float>(12);
                compiler.apply(model);
                const auto& lights = scene.getLights();
                Assert::AreEqual(static_cast<ASizeT>(4), lights.size(), L"two suns and a moon", LINE_INFO());
                const auto places = celestialPlaces(background);
                const auto towards = [](const raytracer::LightInfo& light, const CelestialPlace& place)
                {
                    return dot3(light.direction, place.direction) > static_cast<Float>(0.99999);
                };
                Assert::IsTrue(towards(*lights[1], places.suns[0]), L"the first sun", LINE_INFO());
                Assert::IsTrue(towards(*lights[2], places.suns[1]), L"the second", LINE_INFO());
                Assert::IsTrue(towards(*lights[3], places.bodies[0].place), L"the moon", LINE_INFO());
                Assert::IsTrue(lights[1]->showsDisc && lights[2]->showsDisc, L"the suns' discs", LINE_INFO());
                Assert::IsTrue(!lights[3]->showsDisc && lights[3]->drawnByBackground, L"the moon's own", LINE_INFO());
                Assert::IsTrue(compiler.environmentLight() > Zero<Float>(), L"their light", LINE_INFO());

                // in place
                const auto* const first = lights[1].get();
                background.time = static_cast<Float>(14);
                compiler.apply(model);
                Assert::IsTrue(first == scene.getLights()[1].get(), L"the same light", LINE_INFO());
                Assert::IsTrue(towards(*first, celestialPlaces(background).suns[0]), L"moved", LINE_INFO());
                background.bodies.emplace_back().orbit.start = Zero<Float>();
                compiler.apply(model);
                Assert::AreEqual(static_cast<ASizeT>(5), scene.getLights().size(), L"another moon", LINE_INFO());
                background.bodies.pop_back();
            }
        }

        // Without air the sun lights as it does outside it, and the mean light of all directions follows it
        TEST_METHOD(theSunShinesWithoutAir)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            auto& background = model.background;
            background.kind = BackgroundKind::Sky;
            background.air = false;
            background.latitude = Zero<Float>();
            background.day = static_cast<Float>(79.5);
            background.time = static_cast<Float>(12);
            model.ambient.backgroundShare = One<Float>();
            compiler.apply(model);
            // 125000 lx where 100000 are white
            Assert::AreEqual(static_cast<Float>(1.254), compiler.environmentLight(), static_cast<Float>(0.02),
                             L"overhead", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.254 / 4), compiler.ambientLight(), static_cast<Float>(0.02),
                             L"spread over all directions", LINE_INFO());
            background.time = Zero<Float>();
            compiler.apply(model);
            Assert::AreEqual(Zero<Float>(), compiler.environmentLight(), L"below", LINE_INFO());
            Assert::IsTrue(compiler.ambientLight() > static_cast<Float>(0.3), L"it still shines", LINE_INFO());
        }

        TEST_METHOD(photometricProfilesComeFromTheDataDirectory)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel photometric;
            photometric.name = "downlight";
            photometric.type = LightType::Photometric;
            photometric.profile = "downlight";
            model.lights.push_back(photometric);
            photometric.name = "missing";
            photometric.profile = "no such profile";
            model.lights.push_back(photometric);
            compiler.apply(model);
            std::filesystem::current_path(previous);
            const auto& lights = scene.getLights();
            Assert::IsTrue(lights.at(0)->photometric->profile != nullptr, L"the downlight", LINE_INFO());
            Assert::AreEqual(ASizeT{73}, lights.at(0)->photometric->profile->vertical().size(), L"its angles",
                             LINE_INFO());
            Assert::IsTrue(lights.at(1)->photometric->profile == nullptr, L"none where it doesn't read", LINE_INFO());
        }

        TEST_METHOD(photometricLightsWithAnOpeningGlowFromIt)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            // aimed straight down: u along -x, v along -z
            const auto luminaire = [](const char* const name, const char* const profile, const Float px)
            {
                LightModel light;
                light.name = name;
                light.type = LightType::Photometric;
                light.position = Float3(px, Two<Float>(), Zero<Float>());
                light.target = Float3(px, Zero<Float>(), Zero<Float>());
                light.profile = profile;
                return light;
            };
            // the file's panel, 1.2 long (along u) and 0.3 wide
            auto panel = luminaire("panel", "panel", Zero<Float>());
            panel.opening.kind = PhotometricOpeningKind::Profile;
            model.lights.push_back(panel);
            // the file's disc, 0.4 across, with light up and down
            auto pendant = luminaire("pendant", "pendant", static_cast<Float>(3));
            pendant.opening.kind = PhotometricOpeningKind::Profile;
            model.lights.push_back(pendant);
            // an ellipse of the scene's on a profile without an opening, 0.2 along u and 0.1 along v
            auto oval = luminaire("oval", "downlight", static_cast<Float>(6));
            oval.opening.kind = PhotometricOpeningKind::Ellipse;
            oval.opening.size = Float2(static_cast<Float>(0.2), static_cast<Float>(0.1));
            model.lights.push_back(oval);
            // points: without an opening, and with the opening of a file that has none
            model.lights.push_back(luminaire("point", "panel", static_cast<Float>(9)));
            auto none = luminaire("none", "downlight", static_cast<Float>(12));
            none.opening.kind = PhotometricOpeningKind::Profile;
            model.lights.push_back(none);
            compiler.apply(model);

            const auto& lights = scene.getLights();
            Assert::AreEqual(ASizeT{3}, scene.getSceneObjects().size(), L"three glowing objects", LINE_INFO());
            const auto* panelObject = scene.getSceneObjects().at(0).get();
            const auto& pendantObject = *scene.getSceneObjects().at(1);
            const auto& ovalObject = *scene.getSceneObjects().at(2);
            Assert::IsTrue(dynamic_cast<const raytracer::Box*>(panelObject->getForm()) != nullptr, L"a flat box",
                           LINE_INFO());
            Assert::IsTrue(dynamic_cast<const raytracer::Disc*>(pendantObject.getForm()) != nullptr, L"a disc",
                           LINE_INFO());
            Assert::IsTrue(lights.at(0)->isPhotometric() && lights.at(0)->isShape(), L"the panel's light", LINE_INFO());
            Assert::IsTrue(lights.at(0)->shape->kind == raytracer::ShapeLightKind::Rectangle, L"a rectangle",
                           LINE_INFO());
            Assert::IsFalse(lights.at(0)->shape->twoSided, L"one side", LINE_INFO());
            Assert::IsTrue(lights.at(1)->shape->kind == raytracer::ShapeLightKind::Ellipse, L"an ellipse", LINE_INFO());
            Assert::IsTrue(lights.at(1)->shape->twoSided, L"both sides", LINE_INFO());
            Assert::IsFalse(lights.at(3)->isShape(), L"a point", LINE_INFO());
            Assert::IsFalse(lights.at(4)->isShape(), L"a point where the file gives no opening", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(0).profile != nullptr, L"the panel's profile for the explorer",
                           LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(0).compiled, L"its glowing object", LINE_INFO());
            Assert::IsFalse(compiler.lightInfo(3).compiled, L"none for a point", LINE_INFO());

            // the panel: lit from below, in the light's plane, black above, 1.2 along x and 0.3 along z
            raytracer::FacetIntersection hit{};
            const auto from = [](const Float px, const Float py, const Float pz)
            {
                return Float4(px, py, pz, One<Float>());
            };
            Assert::AreEqual(
                Two<Float>(), hitDistance(*panelObject, from(Half<Float>(), Zero<Float>(), static_cast<Float>(0.1)),
                                          OneY<Float4>(), hit),
                static_cast<Float>(1e-4), L"from below", LINE_INFO()
            );
            Assert::IsTrue(panelObject->emitsAt(hit), L"its front glows", LINE_INFO());
            Assert::IsTrue(
                hitDistance(*panelObject, from(Half<Float>(), static_cast<Float>(3), static_cast<Float>(0.1)),
                            -OneY<Float4>(), hit)
                    < static_cast<Float>(1.01),
                L"from above", LINE_INFO()
            );
            Assert::IsFalse(panelObject->emitsAt(hit), L"its back doesn't", LINE_INFO());
            const auto panelInfo = compiler.lightInfo(0);
            Assert::AreEqual(static_cast<Float>(-0.6), panelInfo.boundsMin[0], static_cast<Float>(1e-3),
                             L"its length", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), panelInfo.boundsMax[0], static_cast<Float>(1e-3),
                             L"its length's other end", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), panelInfo.boundsMax[2], static_cast<Float>(1e-3),
                             L"its width", LINE_INFO());
            Assert::AreEqual(Two<Float>(), panelInfo.boundsMin[1], static_cast<Float>(1e-3), L"in its plane",
                             LINE_INFO());

            // the pendant glows from both sides
            Assert::AreEqual(
                Two<Float>(), hitDistance(pendantObject, from(static_cast<Float>(3.1), Zero<Float>(), Zero<Float>()),
                                          OneY<Float4>(), hit),
                static_cast<Float>(1e-4), L"the pendant from below", LINE_INFO()
            );
            Assert::IsTrue(pendantObject.emitsAt(hit), L"its front glows", LINE_INFO());
            Assert::AreEqual(
                One<Float>(),
                hitDistance(pendantObject, from(static_cast<Float>(3.1), static_cast<Float>(3), Zero<Float>()),
                            -OneY<Float4>(), hit),
                static_cast<Float>(1e-4), L"the pendant from above", LINE_INFO()
            );
            Assert::IsTrue(pendantObject.emitsAt(hit), L"its back too", LINE_INFO());

            // the oval: 0.1 along x, 0.05 along z
            Assert::IsTrue(
                hitDistance(
                    ovalObject, from(static_cast<Float>(6.09), Zero<Float>(), Zero<Float>()), OneY<Float4>(), hit
                ) < static_cast<Float>(100),
                L"within its long axis", LINE_INFO()
            );
            Assert::IsFalse(
                hitDistance(ovalObject, from(static_cast<Float>(6), Zero<Float>(), static_cast<Float>(0.09)),
                            OneY<Float4>(), hit)
                    < static_cast<Float>(100),
                L"beyond its short one", LINE_INFO()
            );

            // another scale or brightness keeps the glowing object and moves it; another kind or profile builds anew
            model.lights[0].opening.scale = Two<Float>();
            model.lights[0].brightness = static_cast<Float>(3);
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects().at(0).get() == panelObject, L"the same object", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.2), compiler.lightInfo(0).boundsMax[0], static_cast<Float>(1e-3),
                             L"twice as long", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.2), scene.getLights().at(0)->shape->radius,
                             static_cast<Float>(1e-5), L"its light too", LINE_INFO());
            model.lights[0].profile = "pendant";
            compiler.apply(model);
            Assert::IsTrue(
                dynamic_cast<const raytracer::Disc*>(scene.getSceneObjects().at(0)->getForm()) != nullptr,
                L"the other file's opening", LINE_INFO()
            );
            model.lights[0].opening.kind = PhotometricOpeningKind::Point;
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, scene.getSceneObjects().size(), L"a point again", LINE_INFO());
            Assert::IsFalse(scene.getLights().at(0)->isShape(), L"its light a point", LINE_INFO());
            std::filesystem::current_path(previous);
        }

        TEST_METHOD(discAndTubeLightsGlowFromTheirShapes)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel disc;
            disc.name = "disc";
            disc.type = LightType::Disc;
            disc.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            disc.rotation = Float3(static_cast<Float>(180), Zero<Float>(), Zero<Float>());
            disc.radius = static_cast<Float>(0.4);
            model.lights.push_back(disc);
            LightModel tube;
            tube.name = "tube";
            tube.type = LightType::Tube;
            tube.position = Float3(Zero<Float>(), One<Float>(), NegativeOne<Float>());
            tube.rotation = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(90));
            tube.radius = static_cast<Float>(0.05);
            tube.length = static_cast<Float>(1.6);
            model.lights.push_back(tube);
            compiler.apply(model);
            const auto& discObject = *scene.getSceneObjects().at(0);
            const auto& tubeObject = *scene.getSceneObjects().at(1);
            Assert::IsTrue(dynamic_cast<const raytracer::Disc*>(discObject.getForm()) != nullptr, L"a disc", LINE_INFO());
            Assert::IsTrue(dynamic_cast<const raytracer::CappedCone*>(tubeObject.getForm()) != nullptr, L"a cylinder",
                           LINE_INFO());
            // the disc faces down: lit from below, black above
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(
                Two<Float>(),
                hitDistance(
                    discObject, Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.1), One<Float>()),
                    OneY<Float4>(), hit
                ),
                static_cast<Float>(1e-4), L"from below", LINE_INFO()
            );
            Assert::IsTrue(discObject.emitsAt(hit), L"its front glows", LINE_INFO());
            Assert::AreEqual(
                One<Float>(),
                hitDistance(
                    discObject,
                    Float4(static_cast<Float>(0.1), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>()),
                    -OneY<Float4>(), hit
                ),
                static_cast<Float>(1e-4), L"from above", LINE_INFO()
            );
            Assert::IsFalse(discObject.emitsAt(hit), L"its back doesn't", LINE_INFO());
            // the tube lies along x, 1.6 long
            const auto info = compiler.lightInfo(1);
            Assert::AreEqual(
                static_cast<Float>(-0.8), info.boundsMin[0], static_cast<Float>(1e-3), L"its end", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.8), info.boundsMax[0], static_cast<Float>(1e-3), L"its other end", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(1.05), info.boundsMax[1], static_cast<Float>(1e-3), L"its radius", LINE_INFO()
            );
            Assert::IsTrue(scene.getLights().at(1)->isShape(), L"its light", LINE_INFO());
        }

        TEST_METHOD(csgFormLightsGlowFromTheirForms)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel star;
            star.name = "star";
            star.type = LightType::Form;
            star.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            star.form = FormModel::of(FormKind::CSG);
            model.lights.push_back(star);
            // a closed mesh without a ball
            auto bitten = star;
            bitten.name = "bitten";
            bitten.position = Float3(static_cast<Float>(4), Two<Float>(), Zero<Float>());
            bitten.form.operands[0].form = FormModel::of(FormKind::Mesh);
            bitten.form.operands[0].form.mesh = "box_frame";
            bitten.form.operands[0].form.fit = Two<Float>();
            model.lights.push_back(bitten);
            // without an end: no light, no object
            auto endless = star;
            endless.name = "endless";
            endless.form.operation = raytracer::CSGOperation::Union;
            endless.form.operands[1].form = FormModel::of(FormKind::Plane);
            model.lights.push_back(endless);
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            const auto& lights = scene.getLights();
            Assert::AreEqual(ASizeT{2}, objects.size(), L"the finite ones' objects", LINE_INFO());
            Assert::IsTrue(lights.at(0)->isForm() && lights.at(1)->isForm(), L"lights", LINE_INFO());
            Assert::IsFalse(lights.at(2)->isForm(), L"no light without an end", LINE_INFO());
            const auto& starObject = *objects.at(0);
            Assert::IsTrue(
                starObject.getForm() == lights.at(0)->form->form.get(), L"the light's own form", LINE_INFO()
            );
            Assert::IsTrue(starObject.getEmittedLight() == lights.at(0).get(), L"its emitter", LINE_INFO());
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(
                One<Float>(), hitDistance(starObject, OneW<Float4>(), OneY<Float4>(), hit),
                static_cast<Float>(1e-4), L"from below", LINE_INFO()
            );
            Assert::IsTrue(starObject.emitsAt(hit), L"it glows", LINE_INFO());
            const auto area = lights.at(0)->form->emittingArea;

            // a deeper crater: the light anew, of less area
            model.lights[0].form.operands[1].placement.scale = Float3(static_cast<Float>(0.9));
            compiler.apply(model);
            Assert::AreEqual(ASizeT{2}, objects.size(), L"still two objects", LINE_INFO());
            Assert::IsTrue(lights.at(0)->isForm(), L"still a light", LINE_INFO());
            Assert::IsTrue(lights.at(0)->form->emittingArea < area, L"its new form", LINE_INFO());
            Assert::IsTrue(
                objects.at(0)->getForm() == lights.at(0)->form->form.get(), L"the object's too", LINE_INFO()
            );
            std::filesystem::current_path(previous);
        }

        // What takes long to build stays while only what the light sends changes: a CSG form's facets, an image's table
        TEST_METHOD(aFormLightsBrightnessLeavesItsFormAndImage)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel star;
            star.type = LightType::Form;
            star.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            star.form = FormModel::of(FormKind::CSG);
            star.texture.image = "star_field";
            model.lights.push_back(star);
            compiler.apply(model);

            const auto& light = *scene.getLights().at(0);
            const auto& object = *scene.getSceneObjects().at(0);
            Assert::IsTrue(light.isForm() && light.surface, L"a light with an image", LINE_INFO());
            const auto picksByImage = [&light]
            {
                return !std::get<raytracer::FacetEmitter>(light.form->emitter).weights.empty();
            };
            Assert::IsTrue(picksByImage(), L"which picks its facets", LINE_INFO());
            const auto* const form = light.form->form.get();
            const auto* const surface = light.surface.get();
            const auto power = luminance(convert<Float3>(light.emittance.rgb()));

            model.lights[0].brightness = Two<Float>() * model.lights[0].brightness;
            compiler.apply(model);
            Assert::AreEqual(
                Two<Float>() * power, luminance(convert<Float3>(light.emittance.rgb())),
                static_cast<Float>(1e-4) * power, L"brighter", LINE_INFO()
            );
            Assert::IsTrue(light.form->form.get() == form && object.getForm() == form, L"the form", LINE_INFO());
            Assert::IsTrue(light.surface.get() == surface, L"the image", LINE_INFO());

            model.lights[0].position = Float3(One<Float>(), Two<Float>(), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(light.form->form.get() == form && object.getForm() == form, L"moved", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(light.position), L"to its place", LINE_INFO());
            Assert::IsTrue(picksByImage(), L"with its image", LINE_INFO());

            // without its image, the facets by their light alone again
            model.lights[0].texture.image.clear();
            compiler.apply(model);
            Assert::IsNull(light.surface.get(), L"no image", LINE_INFO());
            Assert::IsFalse(picksByImage(), L"nor its weights", LINE_INFO());
            std::filesystem::current_path(previous);
        }

        // An edit that leaves nothing of a form light, or something again, takes its glowing object away or brings one
        TEST_METHOD(aFormLightThatBeginsOrEndsToGlowHasItsObject)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel star;
            star.type = LightType::Form;
            star.form = FormModel::of(FormKind::CSG);
            const auto crater = star.form.operands[1].placement;
            star.form.operands[1].placement.scale = Float3(static_cast<Float>(10));
            model.lights.push_back(star);
            compiler.apply(model);
            Assert::IsFalse(scene.getLights().at(0)->isForm(), L"cut away whole", LINE_INFO());
            const auto without = scene.getSceneObjects().size();

            model.lights[0].form.operands[1].placement = crater;
            compiler.apply(model);
            Assert::IsTrue(scene.getLights().at(0)->isForm(), L"a light", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, scene.getSceneObjects().size(), L"its glowing object", LINE_INFO());
            Assert::IsTrue(
                scene.getSceneObjects()[0]->getForm() == scene.getLights()[0]->form->form.get(), L"of its form",
                LINE_INFO()
            );

            model.lights[0] = star;
            compiler.apply(model);
            Assert::IsFalse(scene.getLights().at(0)->isForm(), L"cut away again", LINE_INFO());
            Assert::AreEqual(without, scene.getSceneObjects().size(), L"as at first", LINE_INFO());
        }

        TEST_METHOD(aCSGFormLightOfManyFacetsLightsByATreeOfThem)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            // the perforated plate with its 16 holes
            LightModel plate;
            plate.name = "plate";
            plate.type = LightType::Form;
            plate.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            plate.form = FormModel::of(FormKind::CSGLayer);
            model.lights.push_back(plate);
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            const auto& lights = scene.getLights();
            Assert::AreEqual(ASizeT{1}, objects.size(), L"its glowing object", LINE_INFO());
            // more facets than a light weighs one by one
            Assert::IsTrue(lights.at(0)->isForm(), L"a light's shape", LINE_INFO());
            Assert::IsTrue(
                std::holds_alternative<raytracer::FacetTreeEmitter>(lights.at(0)->form->emitter), L"a tree of its facets",
                LINE_INFO()
            );
            const auto* const object = objects.at(0).get();
            Assert::IsTrue(object->getForm() != nullptr, L"its form", LINE_INFO());
            Assert::IsTrue(object->getEmittedLight() == lights.at(0).get(), L"shadow rays to it", LINE_INFO());
            const auto above = Float4(Zero<Float>(), static_cast<Float>(5), Zero<Float>(), One<Float>());
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(
                static_cast<Float>(2.85), hitDistance(*object, above, -OneY<Float4>(), hit),
                static_cast<Float>(1e-4), L"from above", LINE_INFO()
            );
            Assert::IsTrue(object->emitsAt(hit), L"it glows", LINE_INFO());

            // brighter and larger: in place
            model.lights[0].brightness = Two<Float>();
            model.lights[0].scale = Float3(Two<Float>());
            compiler.apply(model);
            Assert::IsTrue(objects.at(0).get() == object, L"the same object", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(2.7), hitDistance(*object, above, -OneY<Float4>(), hit), static_cast<Float>(1e-4),
                L"twice as thick", LINE_INFO()
            );
            Assert::IsTrue(object->emitsAt(hit), L"it still glows", LINE_INFO());

            // fewer holes: few facets, weighed one by one; the scene anew
            auto& holes = model.lights[0].form.cutouts.front();
            holes.count = {2, 1, 2};
            holes.spacing = Float3(One<Float>(), Zero<Float>(), One<Float>());
            holes.placement.scale = Float3(static_cast<Float>(0.3));
            compiler.apply(model);
            Assert::AreEqual(ASizeT{1}, objects.size(), L"one object", LINE_INFO());
            Assert::IsTrue(lights.at(0)->isForm(), L"a light", LINE_INFO());
            Assert::IsTrue(
                std::holds_alternative<raytracer::FacetEmitter>(lights.at(0)->form->emitter), L"its facets", LINE_INFO()
            );
            Assert::IsTrue(
                objects.at(0)->getEmittedLight() == lights.at(0).get(), L"with shadow rays", LINE_INFO()
            );
        }

        TEST_METHOD(formLightsGlowFromTheirForms)
        {
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel ring;
            ring.name = "ring";
            ring.type = LightType::Form;
            ring.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            ring.form = FormModel::of(FormKind::Torus);
            ring.scale = Float3(Half<Float>(), Half<Float>(), static_cast<Float>(0.25));
            model.lights.push_back(ring);
            auto disc = ring;
            disc.name = "disc";
            disc.position = Float3(Two<Float>(), Two<Float>(), Zero<Float>());
            disc.rotation = Float3(static_cast<Float>(180), Zero<Float>(), Zero<Float>());
            disc.form = FormModel::of(FormKind::Disc);
            model.lights.push_back(disc);
            auto frame = ring;
            frame.name = "frame";
            frame.position = Float3(NegativeTwo<Float>(), Two<Float>(), Zero<Float>());
            frame.form = FormModel::of(FormKind::Mesh);
            frame.form.mesh = "box_frame";
            frame.form.fit = One<Float>();
            frame.scale = One<Float3>();
            model.lights.push_back(frame);
            auto missing = frame;
            missing.name = "missing";
            missing.form.mesh = "no such mesh";
            model.lights.push_back(missing);
            compiler.apply(model);

            const auto& objects = scene.getSceneObjects();
            const auto& lights = scene.getLights();
            Assert::AreEqual(ASizeT{3}, objects.size(), L"no object without its mesh", LINE_INFO());
            const auto& ringObject = *objects.at(0);
            Assert::IsTrue(
                ringObject.getForm() == lights.at(0)->form->form.get(), L"the light's own form", LINE_INFO()
            );
            Assert::IsTrue(ringObject.getEmittedLight() == lights.at(0).get(), L"its emitter", LINE_INFO());
            raytracer::FacetIntersection hit{};
            // its tube's center runs at 0.75 of its radius, 0.375 along x
            Assert::AreEqual(
                Two<Float>() - static_cast<Float>(0.25 * 0.5),
                hitDistance(
                    ringObject, Float4(static_cast<Float>(0.375), Zero<Float>(), Zero<Float>(), One<Float>()),
                    OneY<Float4>(), hit
                ),
                static_cast<Float>(1e-4), L"from below", LINE_INFO()
            );
            Assert::IsTrue(ringObject.emitsAt(hit), L"it glows", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100), hitDistance(ringObject, OneW<Float4>(), OneY<Float4>(), hit),
                             L"through its hole", LINE_INFO());
            const auto& discObject = *objects.at(1);
            hitDistance(
                discObject, Float4(static_cast<Float>(2.1), Zero<Float>(), static_cast<Float>(0.05), One<Float>()),
                OneY<Float4>(), hit
            );
            Assert::IsTrue(discObject.emitsAt(hit), L"the disc's front, turned down", LINE_INFO());
            hitDistance(
                discObject,
                Float4(static_cast<Float>(2.1), static_cast<Float>(4), static_cast<Float>(0.05), One<Float>()),
                -OneY<Float4>(), hit
            );
            Assert::IsFalse(discObject.emitsAt(hit), L"not its back", LINE_INFO());
            Assert::IsTrue(lights.at(2)->isForm(), L"a mesh", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(-2.5), compiler.lightInfo(2).boundsMin[0], static_cast<Float>(1e-3), L"fitted",
                LINE_INFO()
            );
            Assert::IsFalse(lights.at(3)->isForm(), L"no light without its mesh", LINE_INFO());

            // a thinner, wider ring elsewhere: the same object and light
            const auto* const ringLight = lights.at(0).get();
            model.lights[0].form.tubeRadius = static_cast<Float>(0.1);
            model.lights[0].scale = One<Float3>();
            model.lights[0].position = Float3(Zero<Float>(), static_cast<Float>(3), Zero<Float>());
            compiler.apply(model);
            Assert::IsTrue(objects.at(0).get() == &ringObject && lights.at(0).get() == ringLight, L"in place",
                           LINE_INFO());
            Assert::IsTrue(ringObject.getForm() == ringLight->form->form.get(), L"its new form", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(2.9),
                hitDistance(
                    ringObject, Float4(static_cast<Float>(0.9), Zero<Float>(), Zero<Float>(), One<Float>()),
                    OneY<Float4>(), hit
                ),
                static_cast<Float>(1e-4), L"its new placement", LINE_INFO()
            );
            raytracer::SceneIntersection sceneHit{};
            Assert::IsTrue(
                scene.findNearestIntersection(
                    primitives::RayCast{
                        primitives::Ray{
                            Float4(Zero<Float>(), static_cast<Float>(3), static_cast<Float>(-3), One<Float>()),
                            OneZ<Float4>()
                        },
                        primitives::cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)
                    },
                    nullptr, sceneHit
                ) < static_cast<Float>(100),
                L"the scene's tree follows", LINE_INFO()
            );
            // dimmed only: its form is still the light's
            model.lights[0].brightness = Half<Float>();
            compiler.apply(model);
            Assert::IsTrue(ringObject.getForm() == ringLight->form->form.get(), L"its form again", LINE_INFO());

            // another kind of form
            model.lights[0].form = FormModel::of(FormKind::Capsule);
            compiler.apply(model);
            Assert::IsTrue(
                dynamic_cast<const raytracer::RoundCone*>(scene.getSceneObjects().at(0)->getForm()) != nullptr,
                L"a capsule", LINE_INFO()
            );
            std::filesystem::current_path(previous);
        }

        TEST_METHOD(spotEmittersFollowTheirLuminaire)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            model.lights.push_back(spotLight());
            compiler.apply(model);
            const auto* emitter = scene.getSceneObjects().at(0).get();

            // the housing shown: the same object, another form
            model.lights[0].spot.housing = true;
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects().at(0).get() == emitter, L"the same emitter", LINE_INFO());
            Assert::IsTrue(dynamic_cast<const raytracer::CappedCone*>(emitter->getForm()) != nullptr, L"its housing",
                           LINE_INFO());

            // aimed along -x from (2, 0, 0): its opening faces the target
            model.lights[0].position = Float3(Two<Float>(), Zero<Float>(), Zero<Float>());
            compiler.apply(model);
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(
                Two<Float>(),
                hitDistance(
                    *emitter, Float4(Zero<Float>(), static_cast<Float>(0.01), static_cast<Float>(0.02), One<Float>()),
                    OneX<Float4>(), hit
                ),
                static_cast<Float>(1e-4), L"at the shutter", LINE_INFO()
            );
            Assert::IsTrue(emitter->emitsAt(hit), L"the opening", LINE_INFO());
            const auto info = compiler.lightInfo(0);
            Assert::AreEqual(
                Two<Float>(), info.boundsMin[0], static_cast<Float>(1e-3), L"from the shutter's plane", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(2.2), info.boundsMax[0], static_cast<Float>(1e-3), L"to the emitter's", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(-0.1), info.boundsMin[2], static_cast<Float>(1e-3), L"the shutter's reach",
                LINE_INFO()
            );
        }
    };
}
