#include "scenemodel_tests.h"

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the values
    TEST_CLASS (ColorTest)
    {
        public
        :
        static Color given()
        {
            return Color{ColorSpace::XYZ, Float3(0.25f, 0.5f, 0.75f)};
        }

        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(Color{} == Color{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsBySpace)
        {
            {
                auto changed = given();
                changed.space = ColorSpace::HSV;
                Assert::IsFalse(changed == given(), L"changed.space = ColorSpace::HSV;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.space = ColorSpace::HSV;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByValues)
        {
            {
                auto changed = given();
                changed.values[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.values[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.values[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.values[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.values[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.values[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[2] += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(factoriesSetSpaceAndValues)
        {
            Assert::IsTrue(Color::linearSRGB(1.f, 2.f, 3.f) == Color{ColorSpace::LinearSRGB, Float3(1.f, 2.f, 3.f)});
            Assert::IsTrue(Color::grey(0.5f) == Color{ColorSpace::LinearSRGB, Float3(0.5f, 0.5f, 0.5f)});
            Assert::IsTrue(Color::blackbody(3000.f) == Color{ColorSpace::Blackbody, Float3(3000.f, 0.f, 0.f)});
            Assert::IsTrue(Color::illuminant(ColorSpace::D65) == Color{ColorSpace::D65, Float3(0.f, 0.f, 0.f)});
        }
    };
}
