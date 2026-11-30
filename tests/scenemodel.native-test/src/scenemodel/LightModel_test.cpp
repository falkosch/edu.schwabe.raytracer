#include "scenemodel_tests.h"

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (LightModelTest)
    {
        public
        :
        static LightModel given()
        {
            LightModel light;
            light.name = "key";
            light.description = "from the left";
            light.type = LightType::Box;
            light.position = Float3(1.f, 2.f, 3.f);
            light.direction = Float3(0.f, 1.f, 1.f);
            light.angularRadius = 0.5f;
            light.color = Color::blackbody(3000.f);
            light.brightness = 2.f;
            light.radius = 0.25f;
            light.size = Float3(1.f, 0.5f, 2.f);
            light.rotation = Float3(10.f, 20.f, 30.f);
            light.emittingFaces = LightModel::faceBit(1, false);
            return light;
        }

        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(LightModel{} == LightModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByName)
        {
            {
                auto changed = given();
                changed.name = "fill";
                Assert::IsFalse(changed == given(), L"changed.name = 'fill';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.name = 'fill';", LINE_INFO());
            }
        }

        TEST_METHOD(differsByDescription)
        {
            {
                auto changed = given();
                changed.description = "from the right";
                Assert::IsFalse(changed == given(), L"changed.description = 'from the right';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.description = 'from the right';", LINE_INFO());
            }
        }

        TEST_METHOD(differsByType)
        {
            {
                auto changed = given();
                changed.type = LightType::Sphere;
                Assert::IsFalse(changed == given(), L"changed.type = LightType::Sphere;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.type = LightType::Sphere;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByPosition)
        {
            {
                auto changed = given();
                changed.position[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.position[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.position[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.position[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByDirection)
        {
            {
                auto changed = given();
                changed.direction[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.direction[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.direction[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.direction[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.direction[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.direction[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAngularRadius)
        {
            {
                auto changed = given();
                changed.angularRadius += 1.f;
                Assert::IsFalse(changed == given(), L"changed.angularRadius += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.angularRadius += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByColor)
        {
            {
                auto changed = given();
                changed.color = Color::blackbody(4000.f);
                Assert::IsFalse(changed == given(), L"changed.color = Color::blackbody(4000.f);", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color = Color::blackbody(4000.f);", LINE_INFO());
            }
            {
                auto changed = given();
                changed.color.space = ColorSpace::LinearSRGB;
                Assert::IsFalse(changed == given(), L"changed.color.space = ColorSpace::LinearSRGB;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color.space = ColorSpace::LinearSRGB;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByBrightness)
        {
            {
                auto changed = given();
                changed.brightness += 1.f;
                Assert::IsFalse(changed == given(), L"changed.brightness += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.brightness += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRadius)
        {
            {
                auto changed = given();
                changed.radius += 1.f;
                Assert::IsFalse(changed == given(), L"changed.radius += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.radius += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySize)
        {
            {
                auto changed = given();
                changed.size[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.size[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.size[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.size[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.size[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.size[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRotation)
        {
            {
                auto changed = given();
                changed.rotation[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.rotation[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.rotation[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.rotation[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByEmittingFaces)
        {
            {
                auto changed = given();
                changed.emittingFaces = LightModel::AllFaces;
                Assert::IsFalse(changed == given(), L"changed.emittingFaces = LightModel::AllFaces;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.emittingFaces = LightModel::AllFaces;", LINE_INFO());
            }
        }
    };
}
