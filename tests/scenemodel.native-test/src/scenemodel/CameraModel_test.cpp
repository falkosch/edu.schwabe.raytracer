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

        TEST_METHOD(differsByDevice)
        {
            auto changed = given();
            changed.device = DeviceModel{};
            Assert::IsFalse(changed == given(), L"a device", LINE_INFO());
            auto same = given();
            same.device = DeviceModel{};
            Assert::IsTrue(changed == same, L"the same one", LINE_INFO());
            same.device->noise += One<Float>();
            Assert::IsFalse(changed == same, L"another one", LINE_INFO());
        }

        TEST_METHOD(differsBySensorPaletteAndGain)
        {
            auto sensor = given();
            sensor.sensor = raytracer::spectral::Sensor::Silicon;
            Assert::IsTrue(sensor != given(), L"sensor", LINE_INFO());
            auto palette = given();
            palette.palette = raytracer::color::Palette::Iron;
            Assert::IsTrue(palette != given(), L"palette", LINE_INFO());
            auto gain = given();
            gain.automaticGain = true;
            Assert::IsTrue(gain != given(), L"automatic gain", LINE_INFO());
        }

        TEST_METHOD(differsByTemperatureRange)
        {
            auto ranged = given();
            ranged.temperatureRange = Float2(static_cast<Float>(18), static_cast<Float>(38));
            Assert::IsTrue(ranged != given(), L"a range", LINE_INFO());
            auto same = ranged;
            Assert::IsTrue(ranged == same, L"the same range", LINE_INFO());
            same.temperatureRange = Float2(static_cast<Float>(18), static_cast<Float>(39));
            Assert::IsTrue(ranged != same, L"another end", LINE_INFO());
        }

        TEST_METHOD(differsByItsLens)
        {
            auto lens = given();
            lens.lens = LensModel{};
            Assert::IsTrue(lens != given(), L"a lens", LINE_INFO());
            auto same = lens;
            Assert::IsTrue(lens == same, L"the same lens", LINE_INFO());
            same.lens->fNumber = static_cast<Float>(8);
            Assert::IsTrue(lens != same, L"f-number", LINE_INFO());
            same = lens;
            same.lens->focusDistance = static_cast<Float>(2);
            Assert::IsTrue(lens != same, L"focus distance", LINE_INFO());
            same = lens;
            same.lens->sensorWidth = static_cast<Float>(24);
            Assert::IsTrue(lens != same, L"sensor width", LINE_INFO());
            same = lens;
            same.lens->blades = 6;
            Assert::IsTrue(lens != same, L"blades", LINE_INFO());
            same = lens;
            same.lens->diffraction = false;
            Assert::IsTrue(lens != same, L"diffraction", LINE_INFO());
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
