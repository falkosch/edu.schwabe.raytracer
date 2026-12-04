#include "scenemodel_tests.h"

#include <cmath>

namespace scenemodel::test
{
    namespace
    {
        void assertNear(const MFloat4x4& expected, const MFloat4x4& actual, const wchar_t* message)
        {
            for (auto index = 0; index < 16; ++index)
            {
                Assert::AreEqual(expected[index], actual[index], static_cast<Float>(1e-5), message, LINE_INFO());
            }
        }

        void assertNear(const Float3& expected, const Float3& actual, const wchar_t* message)
        {
            for (auto index = Zero<ASizeT>(); index < 3; ++index)
            {
                Assert::AreEqual(expected[index], actual[index], static_cast<Float>(1e-4), message, LINE_INFO());
            }
        }
    }

    TEST_CLASS (CameraCompilationTest)
    {
        public
        :
        // The default camera is the start camera the scenes were composed for: the reset camera moved back by 3.2
        TEST_METHOD(theDefaultIsTheStartCamera)
        {
            raytracer::Camera start;
            start.translate(Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3.2)));
            assertNear(start.getViewMatrix(), compileCamera(CameraModel{}), L"view matrix");
        }

        TEST_METHOD(looksFromThePositionAtTheLookAtPoint)
        {
            CameraModel model;
            model.position = Float3(Two<Float>(), One<Float>(), Two<Float>());
            model.lookAt = OneY<Float3>();
            raytracer::Camera camera;
            camera.setViewMatrix(compileCamera(model));
            const auto position = camera.getWorldPosition();
            Assert::AreEqual(Two<Float>(), x(position), static_cast<Float>(1e-5), L"x", LINE_INFO());
            Assert::AreEqual(One<Float>(), y(position), static_cast<Float>(1e-5), L"y", LINE_INFO());
            Assert::AreEqual(Two<Float>(), z(position), static_cast<Float>(1e-5), L"z", LINE_INFO());
            // the look-at point lies straight ahead: on the view's -z axis
            const auto ahead =
                camera.getViewMatrix() * Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
            Assert::AreEqual(Zero<Float>(), x(ahead), static_cast<Float>(1e-5), L"centered", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(ahead), static_cast<Float>(1e-5), L"level", LINE_INFO());
            Assert::AreEqual(
                -std::sqrt(static_cast<Float>(8)), z(ahead), static_cast<Float>(1e-5), L"in front", LINE_INFO()
            );
        }

        TEST_METHOD(viewsRoundTrip)
        {
            CameraModel model;
            model.position = Float3(NegativeOne<Float>(), Half<Float>(), static_cast<Float>(4));
            model.lookAt = Float3(Half<Float>(), static_cast<Float>(-0.25), Zero<Float>());
            model.fieldOfView = static_cast<Float>(30);
            const auto back = cameraOfView(compileCamera(model), model.fieldOfView, lookAtDistance(model));
            assertNear(model.position, back.position, L"position");
            assertNear(model.lookAt, back.lookAt, L"look-at");
            Assert::AreEqual(static_cast<Float>(30), back.fieldOfView, L"field of view", LINE_INFO());

            // the camera turned by mouse drags (yaw and pitch about its own axes) keeps its place and view direction
            raytracer::Camera camera;
            camera.setViewMatrix(compileCamera(model));
            camera.rotate(Float3(static_cast<Float>(20), static_cast<Float>(-10), Zero<Float>()));
            const auto turned = cameraOfView(camera.getViewMatrix(), static_cast<Float>(45), Two<Float>());
            assertNear(model.position, turned.position, L"turned in place");
            raytracer::Camera again;
            again.setViewMatrix(compileCamera(turned));
            const auto direction = camera.getViewMatrix().row2;
            const auto directionAgain = again.getViewMatrix().row2;
            Assert::AreEqual(
                x(direction), x(directionAgain), static_cast<Float>(1e-5), L"same direction x", LINE_INFO()
            );
            Assert::AreEqual(
                y(direction), y(directionAgain), static_cast<Float>(1e-5), L"same direction y", LINE_INFO()
            );
            Assert::AreEqual(
                z(direction), z(directionAgain), static_cast<Float>(1e-5), L"same direction z", LINE_INFO()
            );
        }

        TEST_METHOD(straightDownAndNowhereStayFinite)
        {
            CameraModel down;
            down.position = Float3(Zero<Float>(), static_cast<Float>(3), Zero<Float>());
            for (const auto& model : {down, CameraModel{One<Float3>(), One<Float3>(), static_cast<Float>(45)}})
            {
                const auto view = compileCamera(model);
                for (auto index = 0; index < 16; ++index)
                {
                    Assert::IsTrue(std::isfinite(view[index]), L"finite", LINE_INFO());
                }
            }
            // looking down, -z is up in the image
            Assert::AreEqual(
                NegativeOne<Float>(), z(compileCamera(down).row1), static_cast<Float>(1e-6), L"up", LINE_INFO()
            );
        }
    };
}
