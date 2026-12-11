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
            return Color{ColorSpace::XYZ, Float3(static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75))};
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
                changed.values[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.values[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.values[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.values[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.values[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.values[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.values[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByLamp)
        {
            {
                auto changed = given();
                changed.lamp = raytracer::spectral::Lamp::Neon;
                Assert::IsFalse(changed == given(), L"changed.lamp = Lamp::Neon;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.lamp = Lamp::Neon;", LINE_INFO());
            }
        }

        // Measured spectra compare by their tables, not by the pointers
        TEST_METHOD(differsBySpectrum)
        {
            const auto table =
                SpectrumTable{{}, static_cast<Float>(400), static_cast<Float>(10), {Half<Float>(), One<Float>()}};
            const auto measured = Color::ofSpectrum(std::make_shared<const SpectrumTable>(table));
            Assert::IsTrue(measured == Color::ofSpectrum(std::make_shared<const SpectrumTable>(table)),
                           L"the same table", LINE_INFO());
            auto other = table;
            other.values[0] = One<Float>();
            Assert::IsFalse(measured == Color::ofSpectrum(std::make_shared<const SpectrumTable>(other)),
                            L"another table", LINE_INFO());
            Assert::IsFalse(measured == Color::ofSpectrum(nullptr), L"none", LINE_INFO());
            Assert::IsTrue(Color::ofSpectrum(nullptr) == Color::ofSpectrum(nullptr), L"neither", LINE_INFO());
        }

        TEST_METHOD(factoriesSetSpaceAndValues)
        {
            Assert::IsTrue(
                Color::linearSRGB(One<Float>(), Two<Float>(), static_cast<Float>(3))
                == Color{ColorSpace::LinearSRGB, Float3(One<Float>(), Two<Float>(), static_cast<Float>(3))}
            );
            Assert::IsTrue(Color::grey(Half<Float>()) == Color{ColorSpace::LinearSRGB, Half<Float3>()});
            Assert::IsTrue(
                Color::blackbody(static_cast<Float>(3000))
                == Color{ColorSpace::Blackbody, Float3(static_cast<Float>(3000), Zero<Float>(), Zero<Float>())}
            );
            Assert::IsTrue(Color::illuminant(ColorSpace::D65) == Color{ColorSpace::D65, Zero<Float3>()});
            Assert::IsTrue(
                Color::ofLamp(raytracer::spectral::Lamp::F11)
                == Color{ColorSpace::Lamp, Zero<Float3>(), raytracer::spectral::Lamp::F11}
            );
            Assert::IsTrue(
                Color::narrowBand(static_cast<Float>(532), Two<Float>())
                == Color{ColorSpace::NarrowBand, Float3(static_cast<Float>(532), Two<Float>(), Zero<Float>())}
            );
        }
    };
}
