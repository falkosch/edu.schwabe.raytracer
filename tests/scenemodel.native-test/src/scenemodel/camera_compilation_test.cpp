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
                Assert::AreEqual(expected[index], actual[index], 1e-5f, message, LINE_INFO());
            }
        }

        void assertNear(const Float3& expected, const Float3& actual, const wchar_t* message)
        {
            for (auto index = Zero<ASizeT>(); index < 3; ++index)
            {
                Assert::AreEqual(expected[index], actual[index], 1e-4f, message, LINE_INFO());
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
            start.translate(Float3(0.f, 0.f, -3.2f));
            assertNear(start.getViewMatrix(), compileCamera(CameraModel{}), L"view matrix");
        }

        TEST_METHOD(looksFromThePositionAtTheLookAtPoint)
        {
            CameraModel model;
            model.position = Float3(2.f, 1.f, 2.f);
            model.lookAt = Float3(0.f, 1.f, 0.f);
            raytracer::Camera camera;
            camera.setViewMatrix(compileCamera(model));
            const auto position = camera.getWorldPosition();
            Assert::AreEqual(2.f, x(position), 1e-5f, L"x", LINE_INFO());
            Assert::AreEqual(1.f, y(position), 1e-5f, L"y", LINE_INFO());
            Assert::AreEqual(2.f, z(position), 1e-5f, L"z", LINE_INFO());
            // the look-at point lies straight ahead: on the view's -z axis
            const auto ahead = camera.getViewMatrix() * Float4(0.f, 1.f, 0.f, 1.f);
            Assert::AreEqual(0.f, x(ahead), 1e-5f, L"centered", LINE_INFO());
            Assert::AreEqual(0.f, y(ahead), 1e-5f, L"level", LINE_INFO());
            Assert::AreEqual(-std::sqrt(8.f), z(ahead), 1e-5f, L"in front", LINE_INFO());
        }

        TEST_METHOD(viewsRoundTrip)
        {
            CameraModel model;
            model.position = Float3(-1.f, 0.5f, 4.f);
            model.lookAt = Float3(0.5f, -0.25f, 0.f);
            model.fieldOfView = 30.f;
            const auto back = cameraOfView(compileCamera(model), model.fieldOfView, lookAtDistance(model));
            assertNear(model.position, back.position, L"position");
            assertNear(model.lookAt, back.lookAt, L"look-at");
            Assert::AreEqual(30.f, back.fieldOfView, L"field of view", LINE_INFO());

            // the camera turned by mouse drags (yaw and pitch about its own axes) keeps its place and view direction
            raytracer::Camera camera;
            camera.setViewMatrix(compileCamera(model));
            camera.rotate(Float3(20.f, -10.f, 0.f));
            const auto turned = cameraOfView(camera.getViewMatrix(), 45.f, 2.f);
            assertNear(model.position, turned.position, L"turned in place");
            raytracer::Camera again;
            again.setViewMatrix(compileCamera(turned));
            const auto direction = camera.getViewMatrix().row2;
            const auto directionAgain = again.getViewMatrix().row2;
            Assert::AreEqual(x(direction), x(directionAgain), 1e-5f, L"same direction x", LINE_INFO());
            Assert::AreEqual(y(direction), y(directionAgain), 1e-5f, L"same direction y", LINE_INFO());
            Assert::AreEqual(z(direction), z(directionAgain), 1e-5f, L"same direction z", LINE_INFO());
        }

        TEST_METHOD(straightDownAndNowhereStayFinite)
        {
            CameraModel down;
            down.position = Float3(0.f, 3.f, 0.f);
            for (const auto& model : {down, CameraModel{Float3(1.f, 1.f, 1.f), Float3(1.f, 1.f, 1.f), 45.f}})
            {
                const auto view = compileCamera(model);
                for (auto index = 0; index < 16; ++index)
                {
                    Assert::IsTrue(std::isfinite(view[index]), L"finite", LINE_INFO());
                }
            }
            // looking down, -z is up in the image
            Assert::AreEqual(-1.f, z(compileCamera(down).row1), 1e-6f, L"up", LINE_INFO());
        }
    };
}
