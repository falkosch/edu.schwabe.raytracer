#include "raytracerui_tests.h"

#include <algorithm>
#include <filesystem>
#include <functional>

namespace raytracerui::test
{
    namespace
    {
        // The render thread's single slot (Raytracer::enqueueWork): a later hand-over replaces work that hasn't run
        struct WorkSlot
        {
            std::function<void()> pending;
            ASizeT handOvers{};

            SceneSession::WorkQueue queue()
            {
                return [this](std::function<void()> work)
                {
                    pending = std::move(work);
                    ++handOvers;
                };
            }

            void run()
            {
                if (pending)
                {
                    const auto work = std::move(pending);
                    pending = nullptr;
                    work();
                }
            }
        };

        raytracer::Scene makeScene()
        {
            return raytracer::Scene{
                std::make_unique<raytracer::WideKDTreeTraverser<raytracer::SceneIntersection>>(),
                std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
            };
        }

        // A scene built in code: a point light and a sphere
        SceneModel smallScene()
        {
            SceneModel scene;
            scene.name = "small";
            LightModel key;
            key.name = "key";
            key.position = Float3(Zero<Float>(), Two<Float>(), Zero<Float>());
            scene.lights.push_back(key);
            ObjectModel ball;
            ball.name = "ball";
            ball.placement.scale = Half<Float3>();
            scene.objects.push_back(ball);
            return scene;
        }

        constexpr SceneEntry SmallScene{"Tests", "small", "Small", nullptr, &smallScene};
    }

    TEST_CLASS (SceneSessionTest)
    {
        public
        :
        TEST_METHOD(opensScenesRightAwayOrThroughTheWork)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};

            Assert::IsTrue(session.open(sceneCatalog()[0], 0, true), L"the Cornell box", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, session.generation(), L"one scene", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, slot.handOvers, L"compiled right away", LINE_INFO());
            const auto statistics = session.statistics();
            Assert::AreEqual(session.model().lights.size(), statistics.lights, L"lights", LINE_INFO());
            Assert::IsTrue(statistics.objects >= session.model().objects.size(), L"objects", LINE_INFO());
            Assert::AreEqual(ASizeT{1452}, statistics.faces, L"the teapot's faces (analytic forms have none)", LINE_INFO());
            Assert::IsTrue(statistics.treeNodes > ASizeT{0}, L"a KD-tree", LINE_INFO());

            Assert::IsTrue(session.open(SmallScene, 1), L"a scene built in code", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, session.generation(), L"another scene", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, slot.handOvers, L"through the work", LINE_INFO());
            slot.run();
            Assert::AreEqual(ASizeT{1}, session.statistics().lights, L"its light", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, session.statistics().objects, L"its sphere", LINE_INFO());

            Assert::IsTrue(session.reload(), L"reloaded", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, session.generation(), L"reloading counts as well", LINE_INFO());
            Assert::IsFalse(session.openFile("scenes/no_such_scene.json"), L"a missing file", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, session.generation(), L"the scene stays", LINE_INFO());
            Assert::IsFalse(session.lastError().empty(), L"why", LINE_INFO());
        }

        TEST_METHOD(addsDuplicatesAndRemoves)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 0, true);

            LightModel fill;
            fill.name = "fill";
            session.addLight(fill);
            Assert::IsTrue(session.selection == SceneSelection{SelectionKind::Light, 1}, L"the new light", LINE_INFO());
            Assert::IsTrue(session.isDirty(), L"edited", LINE_INFO());

            Assert::IsTrue(session.duplicateSelection(), L"duplicated", LINE_INFO());
            Assert::AreEqual(std::string{"fill copy"}, session.model().lights[2].name, L"the copy", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, session.selection.index, L"selected", LINE_INFO());
            session.selection = {SelectionKind::Light, 0};
            session.duplicateSelection();
            Assert::AreEqual(std::string{"key copy"}, session.model().lights[1].name, L"after the original",
                             LINE_INFO());

            // key, key copy, fill, fill copy: removing the key's copy selects the fill, removing the last one the one
            // before it
            Assert::IsTrue(session.removeSelection(), L"removed", LINE_INFO());
            Assert::AreEqual(std::string{"fill"}, session.model().lights[session.selection.index].name, L"the next one",
                             LINE_INFO());
            session.selection = {SelectionKind::Light, 2};
            session.removeSelection();
            Assert::AreEqual(ASizeT{1}, session.selection.index, L"the one before", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, session.model().lights.size(), L"two lights left", LINE_INFO());

            ObjectModel box;
            box.form.kind = FormKind::Box;
            session.addObject(box);
            Assert::IsTrue(session.selection == SceneSelection{SelectionKind::Object, 1}, L"the new object",
                           LINE_INFO());
            session.removeSelection();
            session.removeSelection();
            Assert::IsTrue(session.selection == SceneSelection{}, L"nothing left to select", LINE_INFO());
            Assert::IsFalse(session.removeSelection(), L"nothing to remove", LINE_INFO());
            Assert::IsFalse(session.duplicateSelection(), L"nothing to duplicate", LINE_INFO());

            slot.run();
            Assert::AreEqual(ASizeT{2}, session.statistics().lights, L"compiled lights", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, session.statistics().objects, L"compiled objects", LINE_INFO());

            // a selected portal: duplicated and removed like them, and Light mode's drag takes it; the lights and
            // objects keep their numbers
            PortalModel window;
            window.name = "window";
            session.edit().background.portals.push_back(window);
            Assert::IsFalse(session.draggedPortal().has_value(), L"no portal selected", LINE_INFO());
            session.selection = {SelectionKind::Portal, 0};
            const auto layout = session.layout();
            Assert::AreEqual(ASizeT{0}, *session.draggedPortal(), L"the selected portal", LINE_INFO());
            Assert::IsTrue(session.duplicateSelection(), L"duplicated", LINE_INFO());
            Assert::AreEqual(std::string{"window copy"}, session.model().background.portals[1].name, L"the copy",
                             LINE_INFO());
            Assert::IsTrue(session.selection == SceneSelection{SelectionKind::Portal, 1}, L"selected", LINE_INFO());
            Assert::IsTrue(session.removeSelection(), L"removed", LINE_INFO());
            Assert::IsTrue(session.removeSelection(), L"removed", LINE_INFO());
            Assert::IsTrue(session.model().background.portals.empty(), L"no portals left", LINE_INFO());
            Assert::IsTrue(session.selection == SceneSelection{}, L"nothing selected", LINE_INFO());
            Assert::AreEqual(layout, session.layout(), L"the same layout", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, session.model().lights.size(), L"the lights stay", LINE_INFO());
        }

        // A selected fog: duplicated and removed like the lights and objects, which keep their numbers, and what Object
        // mode drags; its bounds come from the compiler
        TEST_METHOD(aSelectedFogIsDuplicatedAndRemoved)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            FogModel steam;
            steam.name = "steam";
            steam.shape = raytracer::FogShape::Box;
            steam.position = Float3(One<Float>());
            session.edit().fogs.push_back(steam);
            session.commit();
            slot.run();
            Assert::AreEqual(ASizeT{1}, session.fogInfos().size(), L"its bounds", LINE_INFO());
            Assert::IsTrue(session.fogInfo(0).compiled && !session.fogInfo(0).infinite, L"a box", LINE_INFO());
            Assert::IsTrue(allTrue(session.fogInfo(0).boundsMin == Zero<Float3>()), L"from 0", LINE_INFO());
            Assert::IsTrue(allTrue(session.fogInfo(0).boundsMax == Float3(Two<Float>())), L"to 2", LINE_INFO());
            Assert::IsFalse(session.fogInfo(1).compiled, L"no second fog", LINE_INFO());

            Assert::IsFalse(session.draggedFog().has_value(), L"none selected", LINE_INFO());
            Assert::IsFalse(session.hasSelection(), L"nothing selected", LINE_INFO());
            session.selection = {SelectionKind::Fog, 0};
            const auto layout = session.layout();
            Assert::IsTrue(session.hasSelection(), L"selected", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, *session.draggedFog(), L"the selected fog", LINE_INFO());
            Assert::IsTrue(session.duplicateSelection(), L"duplicated", LINE_INFO());
            Assert::AreEqual(std::string{"steam copy"}, session.model().fogs[1].name, L"the copy", LINE_INFO());
            Assert::IsTrue(session.selection == SceneSelection{SelectionKind::Fog, 1}, L"selected", LINE_INFO());
            Assert::IsTrue(session.removeSelection(), L"removed", LINE_INFO());
            Assert::IsTrue(session.selection == SceneSelection{SelectionKind::Fog, 0}, L"the one before", LINE_INFO());
            Assert::IsTrue(session.removeSelection(), L"removed", LINE_INFO());
            Assert::IsTrue(session.model().fogs.empty(), L"no fog left", LINE_INFO());
            Assert::IsTrue(session.selection == SceneSelection{}, L"nothing selected", LINE_INFO());
            Assert::AreEqual(layout, session.layout(), L"the same layout", LINE_INFO());
        }

        // The layout counts the edits that number lights or objects anew; the compiled one follows with the work
        TEST_METHOD(layoutCountsTheEditsThatNumberLightsOrObjectsAnew)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 0, true);
            const auto opened = session.layout();
            Assert::AreEqual(opened, session.compiledLayout(), L"compiled right away", LINE_INFO());

            session.edit().lights[0].position[0] = One<Float>();
            session.commit();
            session.selection = {SelectionKind::Light, 0};
            session.edit().lights[0].type = LightType::Sphere;
            session.commit();
            Assert::AreEqual(opened, session.layout(), L"edits keep the numbers", LINE_INFO());

            session.addObject(ObjectModel{});
            Assert::AreEqual(opened + 1, session.layout(), L"added", LINE_INFO());
            Assert::AreEqual(opened, session.compiledLayout(), L"not compiled yet", LINE_INFO());
            slot.run();
            Assert::AreEqual(opened + 1, session.compiledLayout(), L"compiled", LINE_INFO());

            session.duplicateSelection();
            session.removeSelection();
            Assert::AreEqual(opened + 3, session.layout(), L"duplicated and removed", LINE_INFO());
            session.reload();
            Assert::AreEqual(opened + 4, session.layout(), L"reloaded", LINE_INFO());
            slot.run();
            Assert::AreEqual(opened + 4, session.compiledLayout(), L"the reloaded scene compiled", LINE_INFO());
        }

        // The Metrics panel's Selection shows what the compiled scene knows of a light or object: a mesh's KD-tree, a
        // sphere light's glowing object
        TEST_METHOD(compiledInfosOfOneObjectOrLight)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            Assert::IsTrue(session.open(sceneCatalog()[0], 0, true), L"the Cornell box", LINE_INFO());

            const auto& objects = session.model().objects;
            const auto teapot = std::ranges::find_if(objects, [](const ObjectModel& object)
            {
                return object.form.kind == FormKind::Mesh;
            });
            Assert::IsTrue(teapot != objects.end(), L"the teapot", LINE_INFO());
            const auto info = session.objectInfo(static_cast<ASizeT>(teapot - objects.begin()));
            Assert::AreEqual(ASizeT{1452}, info.faces, L"its faces", LINE_INFO());
            Assert::IsTrue(info.treeNodes > ASizeT{0} && info.treeDepth > ASizeT{0}, L"its KD-tree", LINE_INFO());
            Assert::IsFalse(session.objectInfo(objects.size()).compiled, L"no such object", LINE_INFO());

            Assert::AreEqual(session.model().lights.size(), session.lightInfos().size(), L"per light", LINE_INFO());
            Assert::IsTrue(session.lightInfo(0).compiled, L"the ceiling's box light glows", LINE_INFO());
        }

        // Each hand-over carries the whole model: one that replaces another before it ran loses nothing
        TEST_METHOD(aHandOverReplacingAnotherOneLosesNothing)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 0, true);

            session.edit().lights[0].position[0] = One<Float>();
            session.commit();
            session.addObject(ObjectModel{});
            session.setTreeBalancers({2, 25}, {2, 5});
            Assert::AreEqual(ASizeT{3}, slot.handOvers, L"three hand-overs", LINE_INFO());

            slot.run();
            Assert::AreEqual(One<Float>(), x(scene.getLights()[0]->position), L"the moved light", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, scene.getSceneObjects().size(), L"the added object", LINE_INFO());
            Assert::AreEqual(2, session.sceneBalancer().kind, L"the balancer", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, session.statistics().objects, L"the statistics", LINE_INFO());
        }

        // A mesh balancer picked in the Config panel reaches the meshes loaded before (also one the scene no longer
        // shows) and those loaded later
        // The resources keep a scene's files while it or the scene after it is open, and let them go with the
        // scene after that
        TEST_METHOD(theSecondSceneAfterItReleasesAScenesFiles)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            const auto builtIn = resources.counts().meshes;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};

            session.open(sceneCatalog()[0], 0, true);
            const auto cornellBox = resources.counts().meshes;
            Assert::IsTrue(cornellBox > builtIn, L"the Cornell box's teapot", LINE_INFO());
            session.open(SmallScene, 1, true);
            Assert::AreEqual(cornellBox, resources.counts().meshes, L"kept by the scene after it", LINE_INFO());
            // an edit that builds the scene anew is no other scene
            session.addObject(ObjectModel{});
            slot.run();
            Assert::AreEqual(cornellBox, resources.counts().meshes, L"kept through its edits", LINE_INFO());
            // another scene: a reload of the edited one, whose structure differs
            Assert::IsTrue(session.reload(), L"reloaded", LINE_INFO());
            slot.run();
            Assert::AreEqual(builtIn, resources.counts().meshes, L"released", LINE_INFO());
        }

        TEST_METHOD(theMeshBalancerReachesMeshesLoadedLater)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 0, true);

            // a KD-tree's node count and depth tell its balancer
            using Shape = std::pair<ASizeT, ASizeT>;
            const auto shapeOf = [](const raytracer::Mesh& mesh)
            {
                return Shape{mesh.getGraph()->nodeCount(), mesh.getGraph()->depth()};
            };
            const auto builtBy = [&](const std::string& name, std::unique_ptr<const raytracer::KDTreeBalancer> balancer)
            {
                return shapeOf(*raytracer::Mesh::loadFromOffFile("meshes/" + name + ".off", false, nullptr,
                                                                std::move(balancer)));
            };
            const auto median = [] { return std::make_unique<raytracer::MedianKDTreeBalancer>(); };
            const auto objectSAH = [] { return std::make_unique<raytracer::ObjectSAHKDTreeBalancer>(); };
            const auto meshObject = [](const std::string& name)
            {
                ObjectModel object;
                object.form.kind = FormKind::Mesh;
                object.form.mesh = name;
                return object;
            };

            session.addObject(meshObject("sphere_low"));
            slot.run();
            const auto* sphere = resources.getMesh("sphere_low");
            Assert::IsTrue(shapeOf(*sphere) == builtBy("sphere_low", objectSAH()), L"loaded with the default balancer",
                           LINE_INFO());
            Assert::IsFalse(shapeOf(*sphere) == builtBy("sphere_low", median()),
                            L"another tree than the median balancer's", LINE_INFO());

            session.removeSelection();
            session.setTreeBalancers(session.sceneBalancer(), {2, 5});
            slot.run();
            Assert::IsTrue(shapeOf(*sphere) == builtBy("sphere_low", median()), L"rebuilt, also out of the scene",
                           LINE_INFO());

            session.addObject(meshObject("teapot"));
            slot.run();
            const auto teapot = shapeOf(*resources.getMesh("teapot"));
            Assert::IsTrue(teapot == builtBy("teapot", median()), L"loaded later with the picked balancer",
                           LINE_INFO());
            Assert::IsFalse(teapot == builtBy("teapot", objectSAH()), L"not with the default one", LINE_INFO());
        }

        TEST_METHOD(savingKeepsTheModelAndTheEdits)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 1, true);
            session.edit().camera.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            session.addLight(LightModel{});

            const auto file = std::filesystem::temp_directory_path() / "raytracerui-native-test-scene.json";
            Assert::IsTrue(session.saveAs(file), L"saved", LINE_INFO());
            Assert::IsFalse(session.isDirty(), L"no unsaved edits", LINE_INFO());
            Assert::IsTrue(session.file() == file, L"its file now", LINE_INFO());
            Assert::AreEqual(-1, session.catalogIndex(), L"no catalog entry", LINE_INFO());
            const auto saved = loadSceneFile(file);
            std::filesystem::remove(file);
            Assert::IsTrue(saved.has_value() && *saved == session.model(), L"the same model", LINE_INFO());
        }

        TEST_METHOD(dragsTheSelectionElseTheLast)
        {
            enterDataDirectory();
            auto scene = makeScene();
            raytracer::Resources resources;
            WorkSlot slot;
            SceneSession session{scene, resources, slot.queue()};
            session.open(SmallScene, 0, true);
            session.addLight(LightModel{});
            session.addObject(ObjectModel{});

            session.selection = {SelectionKind::Light, 0};
            Assert::AreEqual(ASizeT{0}, *session.draggedLight(), L"the selected light", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, *session.draggedObject(), L"the last object", LINE_INFO());
            session.selection = {SelectionKind::Object, 0};
            Assert::AreEqual(ASizeT{1}, *session.draggedLight(), L"the last light", LINE_INFO());
            Assert::AreEqual(ASizeT{0}, *session.draggedObject(), L"the selected object", LINE_INFO());
        }
    };
}
