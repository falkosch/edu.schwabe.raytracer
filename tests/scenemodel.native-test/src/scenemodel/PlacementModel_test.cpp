#include "scenemodel_tests.h"

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (PlacementModelTest)
    {
        public
        :
        static PlacementModel given()
        {
            return PlacementModel{
                Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)),
                Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30)),
                Float3(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6)), Anchor::Center
            };
        }

        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(PlacementModel{} == PlacementModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByScale)
        {
            {
                auto changed = given();
                changed.scale[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scale[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scale[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.scale[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scale[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scale[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.scale[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scale[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scale[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRotation)
        {
            {
                auto changed = given();
                changed.rotation[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByTranslation)
        {
            {
                auto changed = given();
                changed.translation[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.translation[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.translation[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.translation[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.translation[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.translation[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.translation[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.translation[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.translation[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAnchor)
        {
            {
                auto changed = given();
                changed.anchor = Anchor::Bottom;
                Assert::IsFalse(changed == given(), L"changed.anchor = Anchor::Bottom;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.anchor = Anchor::Bottom;", LINE_INFO());
            }
        }
    };
}
