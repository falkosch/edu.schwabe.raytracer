#include "scenemodel_tests.h"

#include <filesystem>

#include <raytracing/shading/shaders/IntersectionNormalShader.h>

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
            key.position = Float3(0.f, 2.f, 0.f);
            scene.lights.push_back(key);
            LightModel sphere;
            sphere.name = "sphere light";
            sphere.type = LightType::Sphere;
            sphere.position = Float3(1.f, 1.f, 1.f);
            sphere.radius = 0.1f;
            scene.lights.push_back(sphere);
            LightModel box;
            box.name = "softbox";
            box.type = LightType::Box;
            box.position = Float3(-1.f, 1.f, 0.f);
            box.size = Float3(1.f, 0.02f, 0.5f);
            box.emittingFaces = LightModel::faceBit(1, false);
            scene.lights.push_back(box);

            ObjectModel floor;
            floor.name = "floor";
            floor.form.kind = FormKind::Plane;
            floor.placement.rotation = Float3(-90.f, 0.f, 0.f);
            scene.objects.push_back(floor);
            ObjectModel ball;
            ball.name = "ball";
            ball.form.kind = FormKind::Sphere;
            ball.placement.scale = Float3(0.5f, 0.5f, 0.5f);
            ball.placement.translation = Float3(0.f, -1.f, 0.f);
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
            spot.position = Float3(0.f, 2.f, 0.f);
            spot.target = Float3(0.f, 0.f, 0.f);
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
                    primitives::Ray{point, direction}, primitives::cullingOrientationToMask(-1), Size2(0, 0), 100.f
                },
                nullptr, hit
            );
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
            Assert::AreEqual(std::string{"floor"}, objects[2]->getId(), L"objects after", LINE_INFO());

            const auto infos = compiler.objectInfos();
            Assert::AreEqual(ASizeT{2}, infos.size(), L"infos per model object", LINE_INFO());
            Assert::IsTrue(infos[0].compiled && infos[0].infinite, L"the plane", LINE_INFO());
            // the ball stands on y = -1
            Assert::AreEqual(-1.f, infos[1].boundsMin[1], 1e-5f, L"bottom anchor", LINE_INFO());
            Assert::AreEqual(0.f, infos[1].boundsMax[1], 1e-5f, L"its top", LINE_INFO());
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
            Assert::AreEqual(0.9f, infos[1].boundsMin[0], 1e-5f, L"its radius around its position", LINE_INFO());
            Assert::AreEqual(1.1f, infos[1].boundsMax[2], 1e-5f, L"its radius around its position", LINE_INFO());
            Assert::AreEqual(-1.5f, infos[2].boundsMin[0], 1e-5f, L"the softbox's half size", LINE_INFO());
            Assert::AreEqual(1.01f, infos[2].boundsMax[1], 1e-5f, L"the softbox's half thickness", LINE_INFO());
            Assert::IsFalse(compiler.lightInfo(3).compiled, L"no such light", LINE_INFO());

            model.lights[1].position = Float3(2.f, 1.f, 1.f);
            compiler.apply(model);
            Assert::AreEqual(1.9f, compiler.lightInfo(1).boundsMin[0], 1e-5f, L"moved in place", LINE_INFO());
            Assert::AreEqual(-1.f, compiler.objectInfo(1).boundsMin[1], 1e-5f, L"one object's", LINE_INFO());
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

            model.lights[1].position = Float3(2.f, 1.f, 1.f);
            model.lights[1].brightness = 3.f;
            model.ambient.brightness = 0.25f;
            compiler.apply(model);

            Assert::IsTrue(scene.getLights()[1].get() == sphereLight, L"the same light", LINE_INFO());
            Assert::IsTrue(scene.getSceneObjects()[0].get() == emitter, L"the same emitter", LINE_INFO());
            Assert::AreEqual(2.f, x(sphereLight->position), L"moved", LINE_INFO());
            Assert::AreEqual(3.f * Pi<Float>(), luminance(convert<Float3>(sphereLight->emittance.rgb())), 1e-4f,
                             L"brighter", LINE_INFO());
            Assert::AreEqual(0.25f, x(scene.getAmbientLight().rgb()), 1e-5f, L"ambient", LINE_INFO());
            // the emitter moved with its light: its bounds are around x = 2
            const auto bounds = static_cast<const raytracer::GeometryNode&>(*emitter)
                .includeInBounding(primitives::AxisAlignedBoundingBox{});
            Assert::AreEqual(1.9f, x(bounds.minimum), 1e-5f, L"emitter moved", LINE_INFO());
        }

        TEST_METHOD(movesObjectsInPlace)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            compiler.apply(model);
            const auto* ball = scene.getSceneObjects()[3].get();

            model.objects[1].placement.translation[0] = 1.f;
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"the same object", LINE_INFO());
            Assert::AreEqual(0.5f, compiler.objectInfos()[1].boundsMin[0], 1e-5f, L"moved", LINE_INFO());
        }

        TEST_METHOD(sceneGraphFollowsMovedObjectsAndLights)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            auto model = litScene();
            // below the ball
            model.objects[0].placement.translation = Float3(0.f, -2.f, 0.f);
            compiler.apply(model);
            // what a ray from 5 above the point down meets
            const auto below = [&](const Float px, const Float pz) -> const raytracer::ObjectGeometry*
            {
                raytracer::SceneIntersection hit;
                const primitives::RayCast rayCast{
                    primitives::Ray{Float4(px, 5.f, pz, 1.f), Float4(0.f, -1.f, 0.f, 0.f)},
                    primitives::cullingOrientationToMask(-1), Size2(0, 0), 100.f
                };
                return scene.findNearestIntersection(rayCast, nullptr, hit) < 100.f ? hit.object : nullptr;
            };
            const auto* sphereLight = scene.getSceneObjects()[0].get();
            const auto* floor = scene.getSceneObjects()[2].get();
            const auto* ball = scene.getSceneObjects()[3].get();
            Assert::IsTrue(below(0.1f, 0.1f) == ball, L"the ball", LINE_INFO());
            Assert::IsTrue(below(1.01f, 1.01f) == sphereLight, L"the sphere light", LINE_INFO());

            model.objects[1].placement.translation = Float3(7.f, -1.f, -8.f);
            model.lights[1].position = Float3(-6.f, 1.f, 3.f);
            compiler.apply(model);
            Assert::IsTrue(below(7.1f, -8.1f) == ball, L"the ball where it went", LINE_INFO());
            Assert::IsTrue(below(-6.01f, 3.01f) == sphereLight, L"the light where it went", LINE_INFO());
            Assert::IsTrue(below(0.1f, 0.1f) == floor, L"where the ball was", LINE_INFO());
            Assert::IsTrue(below(1.01f, 1.01f) == floor, L"where the light was", LINE_INFO());

            // an infinite object isn't in the graph
            model.objects[0].placement.translation = Float3(0.f, 3.f, 0.f);
            compiler.apply(model);
            Assert::IsTrue(below(7.1f, -8.1f) == floor, L"the floor above the ball", LINE_INFO());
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
                ChannelModel::constant(Color::grey(0.5f))
            });
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"the same object", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const raytracer::Resources::MultiplyByConstMaterialShader*>(
                ball->getDiffusionShader()), L"the new product", LINE_INFO());

            model.objects[1].material.channelOverride(MaterialChannel::Diffusion).reset();
            model.objects[1].material.type = MaterialType::Metal;
            model.objects[1].material.color = Color::linearSRGB(1.f, 0.5f, 0.25f);
            model.objects[1].material.ior = 1.5f;
            model.objects[1].textureTransform.scale = Float2(2.f, 2.f);
            compiler.apply(model);
            Assert::IsTrue(scene.getSceneObjects()[3].get() == ball, L"still the same object", LINE_INFO());
            const auto* specular = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getSpecularShader());
            Assert::IsNotNull(specular, L"metal F0", LINE_INFO());
            Assert::AreEqual(0.5f, y(specular->getConstant()), 1e-6f, L"its colour", LINE_INFO());
            const auto* diffusion = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getDiffusionShader());
            Assert::AreEqual(0.f, x(diffusion->getConstant()), L"metals don't diffuse", LINE_INFO());
            const auto* eta = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                ball->getRefractionEtaShader());
            Assert::AreEqual(
                x(raytracer::RefractionIndices::refractionEta(raytracer::RefractionIndices::Vacuum, 1.5f)),
                x(eta->getConstant()), L"the ior", LINE_INFO()
            );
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
            mesh.form.fit = 1.f;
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
            Assert::AreEqual(0.5f, x(diffusion->getConstant()), L"grey", LINE_INFO());

            // moving the object that isn't there changes nothing
            model.objects[0].placement.translation[0] = 1.f;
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
            panel.size = Float3(1.f, 0.f, 1.f);
            model.lights.push_back(panel);
            compiler.apply(model);
            const auto bounds = static_cast<const raytracer::GeometryNode&>(*scene.getSceneObjects()[0])
                .includeInBounding(primitives::AxisAlignedBoundingBox{});
            Assert::IsTrue(std::isfinite(y(bounds.maximum)) && y(bounds.maximum) > 0.f, L"a finite thin box",
                           LINE_INFO());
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
                ChannelModel::constant(Color::grey(0.5f))
            });
            object.material.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
            model.objects.push_back(object);
            compiler.apply(model);

            const auto& compiled = *scene.getSceneObjects()[0];
            Assert::IsNotNull(dynamic_cast<const raytracer::Resources::MultiplyByConstMaterialShader*>(
                compiled.getDiffusionShader()), L"the product", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const raytracer::IntersectionNormalShader*>(compiled.getEmittanceShader()),
                              L"normals", LINE_INFO());
            const auto* specular = dynamic_cast<const raytracer::Resources::ConstMaterialShader*>(
                compiled.getSpecularShader());
            Assert::IsNotNull(specular, L"the type's constant", LINE_INFO());
            Assert::AreEqual(0.04f, x(specular->getConstant()), 1e-6f, L"plastic F0", LINE_INFO());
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
                Assert::AreEqual(2.f, hitDistance(emitter, Float4(0.03f, 0.f, 0.02f, 1.f), OneY<Float4>(), hit), 1e-4f,
                                 L"at the shutter", LINE_INFO());
                Assert::IsTrue(emitter.emitsAt(hit), L"glows", LINE_INFO());
                Assert::AreEqual(-1.f, y(hit.surfaceNormal), 1e-5f, L"towards the target", LINE_INFO());
                // its back doesn't
                Assert::IsTrue(hitDistance(emitter, Float4(0.03f, 4.f, 0.02f, 1.f), -OneY<Float4>(), hit) < 100.f,
                               L"the back", LINE_INFO());
                Assert::IsFalse(emitter.emitsAt(hit), L"is black", LINE_INFO());

                const auto info = compiler.lightInfo(0);
                Assert::IsTrue(info.compiled, L"a glowing object", LINE_INFO());
                Assert::AreEqual(-0.1f, info.boundsMin[0], 1e-4f, L"the shutter's half size", LINE_INFO());
                Assert::AreEqual(2.f, info.boundsMin[1], 1e-3f, L"in the shutter's plane", LINE_INFO());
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
                Assert::AreEqual(2.f, info.boundsMin[1], 1e-3f, message, LINE_INFO());
                Assert::AreEqual(2.2f, info.boundsMax[1], 1e-3f, message, LINE_INFO());
                Assert::AreEqual(0.1f, info.boundsMax[0], 1e-3f, message, LINE_INFO());

                // the opening glows (a point emitter's shows nothing to see), the housing's side doesn't
                raytracer::FacetIntersection hit{};
                Assert::AreEqual(2.f, hitDistance(emitter, Float4(0.03f, 0.f, 0.02f, 1.f), OneY<Float4>(), hit), 1e-4f,
                                 message, LINE_INFO());
                Assert::AreEqual(glows, emitter.emitsAt(hit), message, LINE_INFO());
                Assert::IsTrue(hitDistance(emitter, Float4(3.f, 2.15f, 0.003f, 1.f), -OneX<Float4>(), hit) < 100.f,
                               message, LINE_INFO());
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
            point.spot.emitter.radius = 0.f;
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
                    light.spot.barnDoors = SpotBarnDoorsModel{Float2(0.4f, 0.3f), 0.1f};
                }
                else
                {
                    light.spot.tilt = Float2(25.f, 0.f);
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
                Assert::AreEqual(2.2f, info.boundsMax[1], 1e-3f, L"from the emitter's plane", LINE_INFO());
                // the opening's middle glows: where the shutter's plane crosses the axis
                raytracer::FacetIntersection hit{};
                Assert::AreEqual(2.f, hitDistance(emitter, Float4(0.f, 0.f, 0.001f, 1.f), OneY<Float4>(), hit), 2e-3f,
                                 L"the opening's middle", LINE_INFO());
                Assert::IsTrue(emitter.emitsAt(hit), L"glows", LINE_INFO());
                if (doors)
                {
                    // the flaps reach 0.1 below the shutter, the opening 0.2 wide along u (x) there
                    Assert::AreEqual(1.9f, info.boundsMin[1], 1e-3f, L"to the barn doors", LINE_INFO());
                    Assert::IsTrue(info.boundsMax[0] > 0.2f, L"their opening's width", LINE_INFO());
                }
                else
                {
                    // the tilted top reaches below the shutter's center on one side, above it on the other
                    Assert::IsTrue(info.boundsMin[1] < 1.97f, L"tilted down", LINE_INFO());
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
            model.lights.back().spot.gobo = SpotGoboModel{"window", GoboPlane::Gate, 0.f};
            model.lights.push_back(spotLight());
            model.lights.back().name = "missing";
            model.lights.back().spot.gobo = SpotGoboModel{"no such gobo", GoboPlane::Gate, 0.f};
            compiler.apply(model);
            std::filesystem::current_path(previous);
            const auto& lights = scene.getLights();
            Assert::IsTrue(lights.at(0)->spot->gobo != nullptr, L"the window", LINE_INFO());
            Assert::IsTrue(lights.at(0)->spot->gobo == resources.getGobo("window"), L"loaded once", LINE_INFO());
            Assert::IsTrue(lights.at(1)->spot->gobo == nullptr, L"none where it doesn't load", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(0).gobo == lights.at(0)->spot->gobo, L"published", LINE_INFO());
            Assert::IsTrue(compiler.lightInfo(1).gobo == nullptr, L"none to publish", LINE_INFO());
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

        TEST_METHOD(discAndTubeLightsGlowFromTheirShapes)
        {
            auto scene = makeScene();
            raytracer::Resources resources;
            SceneCompiler compiler{scene, resources};
            SceneModel model;
            LightModel disc;
            disc.name = "disc";
            disc.type = LightType::Disc;
            disc.position = Float3(0.f, 2.f, 0.f);
            disc.rotation = Float3(180.f, 0.f, 0.f);
            disc.radius = 0.4f;
            model.lights.push_back(disc);
            LightModel tube;
            tube.name = "tube";
            tube.type = LightType::Tube;
            tube.position = Float3(0.f, 1.f, -1.f);
            tube.rotation = Float3(0.f, 0.f, 90.f);
            tube.radius = 0.05f;
            tube.length = 1.6f;
            model.lights.push_back(tube);
            compiler.apply(model);
            const auto& discObject = *scene.getSceneObjects().at(0);
            const auto& tubeObject = *scene.getSceneObjects().at(1);
            Assert::IsTrue(dynamic_cast<const raytracer::Disc*>(discObject.getForm()) != nullptr, L"a disc", LINE_INFO());
            Assert::IsTrue(dynamic_cast<const raytracer::CappedCone*>(tubeObject.getForm()) != nullptr, L"a cylinder",
                           LINE_INFO());
            // the disc faces down: lit from below, black above
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(2.f, hitDistance(discObject, Float4(0.1f, 0.f, 0.1f, 1.f), OneY<Float4>(), hit), 1e-4f,
                             L"from below", LINE_INFO());
            Assert::IsTrue(discObject.emitsAt(hit), L"its front glows", LINE_INFO());
            Assert::AreEqual(1.f, hitDistance(discObject, Float4(0.1f, 3.f, 0.1f, 1.f), -OneY<Float4>(), hit), 1e-4f,
                             L"from above", LINE_INFO());
            Assert::IsFalse(discObject.emitsAt(hit), L"its back doesn't", LINE_INFO());
            // the tube lies along x, 1.6 long
            const auto info = compiler.lightInfo(1);
            Assert::AreEqual(-0.8f, info.boundsMin[0], 1e-3f, L"its end", LINE_INFO());
            Assert::AreEqual(0.8f, info.boundsMax[0], 1e-3f, L"its other end", LINE_INFO());
            Assert::AreEqual(1.05f, info.boundsMax[1], 1e-3f, L"its radius", LINE_INFO());
            Assert::IsTrue(scene.getLights().at(1)->isShape(), L"its light", LINE_INFO());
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
            ring.position = Float3(0.f, 2.f, 0.f);
            ring.form = FormModel::of(FormKind::Torus);
            ring.scale = Float3(0.5f, 0.5f, 0.25f);
            model.lights.push_back(ring);
            auto disc = ring;
            disc.name = "disc";
            disc.position = Float3(2.f, 2.f, 0.f);
            disc.rotation = Float3(180.f, 0.f, 0.f);
            disc.form = FormModel::of(FormKind::Disc);
            model.lights.push_back(disc);
            auto frame = ring;
            frame.name = "frame";
            frame.position = Float3(-2.f, 2.f, 0.f);
            frame.form = FormModel::of(FormKind::Mesh);
            frame.form.mesh = "box_frame";
            frame.form.fit = 1.f;
            frame.scale = Float3(1.f, 1.f, 1.f);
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
                2.f - 0.25f * 0.5f, hitDistance(ringObject, Float4(0.375f, 0.f, 0.f, 1.f), OneY<Float4>(), hit), 1e-4f,
                L"from below", LINE_INFO()
            );
            Assert::IsTrue(ringObject.emitsAt(hit), L"it glows", LINE_INFO());
            Assert::AreEqual(100.f, hitDistance(ringObject, Float4(0.f, 0.f, 0.f, 1.f), OneY<Float4>(), hit),
                             L"through its hole", LINE_INFO());
            const auto& discObject = *objects.at(1);
            hitDistance(discObject, Float4(2.1f, 0.f, 0.05f, 1.f), OneY<Float4>(), hit);
            Assert::IsTrue(discObject.emitsAt(hit), L"the disc's front, turned down", LINE_INFO());
            hitDistance(discObject, Float4(2.1f, 4.f, 0.05f, 1.f), -OneY<Float4>(), hit);
            Assert::IsFalse(discObject.emitsAt(hit), L"not its back", LINE_INFO());
            Assert::IsTrue(lights.at(2)->isForm(), L"a mesh", LINE_INFO());
            Assert::AreEqual(-2.5f, compiler.lightInfo(2).boundsMin[0], 1e-3f, L"fitted", LINE_INFO());
            Assert::IsFalse(lights.at(3)->isForm(), L"no light without its mesh", LINE_INFO());

            // a thinner, wider ring elsewhere: the same object and light
            const auto* const ringLight = lights.at(0).get();
            model.lights[0].form.tubeRadius = 0.1f;
            model.lights[0].scale = Float3(1.f, 1.f, 1.f);
            model.lights[0].position = Float3(0.f, 3.f, 0.f);
            compiler.apply(model);
            Assert::IsTrue(objects.at(0).get() == &ringObject && lights.at(0).get() == ringLight, L"in place",
                           LINE_INFO());
            Assert::IsTrue(ringObject.getForm() == ringLight->form->form.get(), L"its new form", LINE_INFO());
            Assert::AreEqual(2.9f, hitDistance(ringObject, Float4(0.9f, 0.f, 0.f, 1.f), OneY<Float4>(), hit), 1e-4f,
                             L"its new placement", LINE_INFO());
            raytracer::SceneIntersection sceneHit{};
            Assert::IsTrue(scene.findNearestIntersection(
                               primitives::RayCast{
                                   primitives::Ray{Float4(0.f, 3.f, -3.f, 1.f), OneZ<Float4>()},
                                   primitives::cullingOrientationToMask(-1), Size2(0, 0), 100.f
                               },
                               nullptr, sceneHit
                           ) < 100.f, L"the scene's tree follows", LINE_INFO());
            // dimmed only: its form is still the light's
            model.lights[0].brightness = 0.5f;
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
            model.lights[0].position = Float3(2.f, 0.f, 0.f);
            compiler.apply(model);
            raytracer::FacetIntersection hit{};
            Assert::AreEqual(2.f, hitDistance(*emitter, Float4(0.f, 0.01f, 0.02f, 1.f), OneX<Float4>(), hit), 1e-4f,
                             L"at the shutter", LINE_INFO());
            Assert::IsTrue(emitter->emitsAt(hit), L"the opening", LINE_INFO());
            const auto info = compiler.lightInfo(0);
            Assert::AreEqual(2.f, info.boundsMin[0], 1e-3f, L"from the shutter's plane", LINE_INFO());
            Assert::AreEqual(2.2f, info.boundsMax[0], 1e-3f, L"to the emitter's", LINE_INFO());
            Assert::AreEqual(-0.1f, info.boundsMin[2], 1e-3f, L"the shutter's reach", LINE_INFO());
        }
    };
}
