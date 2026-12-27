#include "raytracerui_tests.h"

#include <tests/procedural_scene.h>

#include <algorithm>
#include <set>
#include <string>

namespace raytracerui::test
{
    TEST_CLASS (ProceduralSceneTest)
    {
        public
        :
        TEST_METHOD(aSeedGivesItsCity)
        {
            const auto city = proceduralScene(3);
            Assert::IsTrue(city == proceduralScene(3), L"the same seed", LINE_INFO());
            const auto other = proceduralScene(4);
            Assert::IsFalse(city.objects == other.objects, L"another seed's objects", LINE_INFO());
            Assert::IsFalse(city.lights == other.lights, L"another seed's lights", LINE_INFO());
        }

        // The scene is the stress test for many objects and point lights (PointLightTree, the explorer's lists)
        TEST_METHOD(everyCityIsLarge)
        {
            for (UInt_32 seed = 0; seed < 8; ++seed)
            {
                const auto city = proceduralScene(seed);
                Assert::IsTrue(city.objects.size() >= 8000, L"objects", LINE_INFO());
                const auto points = std::ranges::count(city.lights, LightType::Point, &LightModel::type);
                Assert::IsTrue(points >= 343, L"point lights", LINE_INFO());
            }
        }

        // The explorer lists the objects by their names
        TEST_METHOD(everyObjectAndLightHasANameOfItsOwn)
        {
            const auto city = proceduralScene();
            std::set<std::string> names;
            for (const auto& object : city.objects)
            {
                Assert::IsTrue(names.insert(object.name).second, L"an object", LINE_INFO());
            }
            names.clear();
            for (const auto& light : city.lights)
            {
                Assert::IsTrue(names.insert(light.name).second, L"a light", LINE_INFO());
            }
        }

        // The camera of the catalog's city looks at every other one too: none of its buildings stands around it
        TEST_METHOD(theCameraStandsFree)
        {
            for (UInt_32 seed = 0; seed < 8; ++seed)
            {
                const auto city = proceduralScene(seed);
                for (const auto& object : city.objects)
                {
                    if (object.form.kind == FormKind::Plane)
                    {
                        continue;
                    }
                    const auto distance = abs(city.camera.position - object.placement.translation);
                    Assert::IsTrue(
                        anyTrue(distance > object.placement.scale + Float3(static_cast<Float>(0.5))),
                        L"an object around the camera", LINE_INFO()
                    );
                }
            }
        }
    };
}
