#include "scenemodel_tests.h"

#include <scenemodel/camera_compilation.h>
#include <scenemodel/lens_compilation.h>

#include <cmath>

namespace scenemodel::test
{
    namespace
    {
        // A 35 mm camera 4 m from what it looks at, 10 units per metre
        constexpr auto UnitsPerMeter = static_cast<Float>(10);

        [[nodiscard]] CameraModel cameraWithLens()
        {
            CameraModel camera;
            camera.position = Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(40));
            camera.lookAt = Zero<Float3>();
            camera.fieldOfView = static_cast<Float>(40);
            camera.lens = LensModel{};
            return camera;
        }
    }

    TEST_CLASS(LensCompilationTest)
    {
    public:
        TEST_METHOD(aCameraWithoutALensIsAPinhole)
        {
            auto camera = cameraWithLens();
            camera.lens.reset();
            Assert::IsFalse(compileLens(camera, UnitsPerMeter).isOpen(), L"no lens", LINE_INFO());
            Assert::IsTrue(compileLens(camera, UnitsPerMeter) == raytracer::ThinLens{}, L"empty", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), focalLength(camera, UnitsPerMeter, One<Float>()), L"none", LINE_INFO());
        }

        TEST_METHOD(theFocusIsAtTheLookAtPointUnlessGiven)
        {
            auto camera = cameraWithLens();
            Assert::AreEqual(static_cast<Float>(40), compileLens(camera, UnitsPerMeter).focusDistance,
                             static_cast<Float>(1e-4), L"the look-at point's distance", LINE_INFO());
            camera.lens->focusDistance = static_cast<Float>(25);
            Assert::AreEqual(static_cast<Float>(25), compileLens(camera, UnitsPerMeter).focusDistance,
                             L"its own", LINE_INFO());
        }

        TEST_METHOD(theSensorsWidthIsInTheScenesUnits)
        {
            const auto lens = compileLens(cameraWithLens(), UnitsPerMeter);
            Assert::AreEqual(static_cast<Float>(0.36), lens.sensorWidth, static_cast<Float>(1e-6), L"36 mm",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(2.8), lens.fNumber, L"f-number", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), lens.blades, L"round", LINE_INFO());
            Assert::IsTrue(lens.diffracts, L"diffraction", LINE_INFO());
            Assert::AreEqual(UnitsPerMeter, lens.unitsPerMeter, L"the scene's size", LINE_INFO());
        }

        // The thin lens equation: 1 / f = 1 / v + 1 / s, the sensor v behind the lens where it fills the field of
        // view, the focus s before it
        TEST_METHOD(theFocalLengthIsTheThinLensEquations)
        {
            const auto camera = cameraWithLens();
            for (const auto aspect : {One<Float>(), OneHalf<Float>()})
            {
                const auto halfAngle = static_cast<Float>(20) * Pi<Float>() / static_cast<Float>(180);
                // the vertical field of view and the sensor's width: its height is the width per the aspect
                const auto sensor = static_cast<Float>(18) / (aspect * std::tan(halfAngle));
                const auto focus = static_cast<Float>(4000);
                const auto expected = sensor * focus / (sensor + focus);
                Assert::AreEqual(expected, focalLength(camera, UnitsPerMeter, aspect),
                                 expected * static_cast<Float>(1e-4), L"millimetres", LINE_INFO());
            }
        }

        // A camera at its own look-at point has nothing to focus on
        TEST_METHOD(aLensWithoutAFocusIsAPinhole)
        {
            auto camera = cameraWithLens();
            camera.lookAt = camera.position;
            Assert::IsFalse(compileLens(camera, UnitsPerMeter).isOpen(), L"no distance", LINE_INFO());
        }
    };
}
