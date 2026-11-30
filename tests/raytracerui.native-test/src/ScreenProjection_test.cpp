#include "raytracerui_tests.h"

#include <ScreenProjection.h>

#include <cmath>

namespace raytracerui::test
{
    namespace
    {
        // The camera from (1, 0.5, 3) towards the origin, 50 degrees, for a window of 320 x 200
        raytracer::Camera tiltedCamera()
        {
            raytracer::Camera camera;
            camera.setProjection(50.f, Float2(320.f, 200.f), Float2(0.01f, 2.f));
            CameraModel model;
            model.position = Float3(1.f, 0.5f, 3.f);
            model.lookAt = Float3(0.f, 0.f, 0.f);
            model.fieldOfView = 50.f;
            camera.setViewMatrix(compileCamera(model));
            return camera;
        }

        // The ray through the center of the image pixel, as the raytracer casts it (PixelRays, one sub-sample)
        std::pair<Float4, Float4> pixelRay(
            const raytracer::Camera& camera, const Size2& resolution, const ASizeT column, const ASizeT row
        )
        {
            const auto columns = static_cast<Float>(x(resolution));
            const auto rows = static_cast<Float>(y(resolution));
            const auto u = (static_cast<Float>(column) + 0.5f) / columns;
            const auto v = (static_cast<Float>(row) + 0.5f) / rows;
            const auto nearPoint = camera.getVFNearTopLeft() + camera.getVFNearRightDirection() * Float4(u)
                + camera.getVFNearBottomDirection() * Float4(v);
            const auto farPoint = camera.getVFFarTopLeft() + camera.getVFFarRightDirection() * Float4(u)
                + camera.getVFFarBottomDirection() * Float4(v);
            return {nearPoint, normalize3(farPoint - nearPoint)};
        }
    }

    TEST_CLASS (ScreenProjectionTest)
    {
        public
        :
        // A point shows where the rays of its pixel pass: in that pixel of the image stretched over the window (here
        // half the window's size), row 0 at the window's bottom (within the float precision of the frustum's planes)
        TEST_METHOD(pointsShowInThePixelsWhoseRaysPassThem)
        {
            const auto camera = tiltedCamera();
            const auto projection = ScreenProjection{camera, Size2(320, 200)};
            const auto resolution = Size2(160, 100);
            for (const auto& [column, row] : {std::pair<ASizeT, ASizeT>{0, 0}, {159, 99}, {80, 50}, {3, 97}, {120, 7}})
            {
                const auto [origin, direction] = pixelRay(camera, resolution, column, row);
                const auto point = origin + direction * Float4(4.f);
                const auto window = projection.toWindow(point);
                Assert::IsTrue(window.has_value(), L"in front of the camera", LINE_INFO());
                Assert::AreEqual((static_cast<Float>(column) + 0.5f) * 2.f, x(*window), 0.05f, L"its column",
                                 LINE_INFO());
                Assert::AreEqual(200.f - (static_cast<Float>(row) + 0.5f) * 2.f, y(*window), 0.05f, L"its row",
                                 LINE_INFO());
                const auto pixel = projection.imagePixel(*window, resolution);
                Assert::IsTrue(pixel.has_value(), L"in the window", LINE_INFO());
                Assert::AreEqual(column, static_cast<ASizeT>(x(*pixel)), L"the pixel's column", LINE_INFO());
                Assert::AreEqual(row, static_cast<ASizeT>(y(*pixel)), L"the pixel's row", LINE_INFO());
                Assert::AreEqual(4.f * dot3(direction, normalize3(Float4(-1.f, -0.5f, -3.f, 0.f))),
                                 projection.depth(point) - projection.depth(origin), 1e-3f, L"its depth", LINE_INFO());
            }
            Assert::IsFalse(projection.imagePixel(Float2(320.f, 10.f), resolution).has_value(), L"right of the window",
                            LINE_INFO());
            Assert::IsFalse(projection.imagePixel(Float2(10.f, -0.5f), resolution).has_value(), L"above the window",
                            LINE_INFO());
        }

        // Edges that pass behind the camera show up to the near plane; points behind it don't show
        TEST_METHOD(segmentsAreCutOffAtTheNearPlane)
        {
            raytracer::Camera camera;
            camera.setProjection(45.f, Float2(200.f, 200.f), Float2(0.01f, 2.f));
            camera.setViewMatrix(compileCamera(CameraModel{}));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};

            const auto behind = Float4(0.f, 0.f, 4.f, 1.f);
            const auto ahead = Float4(0.5f, 0.f, 0.f, 1.f);
            Assert::IsFalse(projection.toWindow(behind).has_value(), L"behind the camera", LINE_INFO());
            Assert::IsFalse(projection.segment(behind, Float4(1.f, 0.f, 5.f, 1.f)).has_value(), L"all behind",
                            LINE_INFO());
            const auto cut = projection.segment(behind, ahead);
            Assert::IsTrue(cut.has_value(), L"partly in front", LINE_INFO());
            Assert::AreEqual(x(*projection.toWindow(ahead)), x(cut->second), 1e-3f, L"the end in front stays",
                             LINE_INFO());
            Assert::IsTrue(std::isfinite(x(cut->first)) && std::isfinite(y(cut->first)), L"the cut end",
                           LINE_INFO());
            Assert::AreEqual(100.f, y(cut->first), 1e-2f, L"level with the camera", LINE_INFO());
            Assert::IsTrue(x(cut->first) > 200.f, L"far right, where the edge leaves the view", LINE_INFO());

            const auto center = projection.toWindow(Float4(0.f, 0.f, 0.f, 1.f));
            Assert::AreEqual(100.f, x(*center), 1e-3f, L"the look-at point in the middle", LINE_INFO());
            Assert::AreEqual(100.f, y(*center), 1e-3f, L"the look-at point in the middle", LINE_INFO());
            Assert::IsTrue(x(*projection.toWindow(ahead)) > 100.f, L"+x to the right", LINE_INFO());
            Assert::IsTrue(y(*projection.toWindow(Float4(0.f, 0.5f, 0.f, 1.f))) < 100.f, L"+y up", LINE_INFO());

            const auto bounds = projection.windowBounds(primitives::AxisAlignedBoundingBox(
                Float4(-0.1f, -0.1f, -0.1f, 1.f), Float4(0.1f, 0.1f, 0.1f, 1.f)));
            Assert::IsTrue(bounds && x(bounds->first) < 100.f && x(bounds->second) > 100.f, L"around the middle",
                           LINE_INFO());
            Assert::IsFalse(projection.windowBounds(primitives::AxisAlignedBoundingBox(
                                Float4(-0.1f, -0.1f, 3.f, 1.f), Float4(0.1f, 0.1f, 3.5f, 1.f))).has_value(),
                            L"around the camera", LINE_INFO());
        }
    };
}
