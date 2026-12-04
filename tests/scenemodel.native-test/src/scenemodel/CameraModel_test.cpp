#include "scenemodel_tests.h"

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (CameraModelTest)
    {
        public
        :
        static CameraModel given()
        {
            return CameraModel{
                Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)),
                Float3(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6)), static_cast<Float>(30)
            };
        }

        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(CameraModel{} == CameraModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByPosition)
        {
            {
                auto changed = given();
                changed.position[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByLookAt)
        {
            {
                auto changed = given();
                changed.lookAt[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.lookAt[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.lookAt[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.lookAt[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.lookAt[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.lookAt[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByFieldOfView)
        {
            {
                auto changed = given();
                changed.fieldOfView += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.fieldOfView += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.fieldOfView += One<Float>();", LINE_INFO());
            }
        }
    };
}
