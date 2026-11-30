#include "scenemodel_tests.h"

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
            model.objects[1].textureTransform.scale = {2.f, 2.f};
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
    };
}
