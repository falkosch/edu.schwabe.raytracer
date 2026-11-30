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
            return CameraModel{Float3(1.f, 2.f, 3.f), Float3(4.f, 5.f, 6.f), 30.f};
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

        TEST_METHOD(differsByLookAt)
        {
            {
                auto changed = given();
                changed.lookAt[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.lookAt[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.lookAt[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.lookAt[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.lookAt[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.lookAt[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lookAt[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByFieldOfView)
        {
            {
                auto changed = given();
                changed.fieldOfView += 1.f;
                Assert::IsFalse(changed == given(), L"changed.fieldOfView += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.fieldOfView += 1.f;", LINE_INFO());
            }
        }
    };
}
