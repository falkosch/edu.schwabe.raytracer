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
            camera.setProjection(
                static_cast<Float>(50), Float2(static_cast<Float>(320), static_cast<Float>(200)),
                Float2(static_cast<Float>(0.01), Two<Float>())
            );
            CameraModel model;
            model.position = Float3(One<Float>(), Half<Float>(), static_cast<Float>(3));
            model.lookAt = Zero<Float3>();
            model.fieldOfView = static_cast<Float>(50);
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
            const auto u = (static_cast<Float>(column) + Half<Float>()) / columns;
            const auto v = (static_cast<Float>(row) + Half<Float>()) / rows;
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
                const auto point = origin + direction * Float4(static_cast<Float>(4));
                const auto window = projection.toWindow(point);
                Assert::IsTrue(window.has_value(), L"in front of the camera", LINE_INFO());
                Assert::AreEqual(
                    (static_cast<Float>(column) + Half<Float>()) * Two<Float>(), x(*window), static_cast<Float>(0.05),
                    L"its column", LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(200) - (static_cast<Float>(row) + Half<Float>()) * Two<Float>(), y(*window),
                    static_cast<Float>(0.05), L"its row", LINE_INFO()
                );
                const auto pixel = projection.imagePixel(*window, resolution);
                Assert::IsTrue(pixel.has_value(), L"in the window", LINE_INFO());
                Assert::AreEqual(column, static_cast<ASizeT>(x(*pixel)), L"the pixel's column", LINE_INFO());
                Assert::AreEqual(row, static_cast<ASizeT>(y(*pixel)), L"the pixel's row", LINE_INFO());
                Assert::AreEqual(
                    static_cast<Float>(4)
                        * dot3(
                            direction, normalize3(Float4(
                                           NegativeOne<Float>(), -Half<Float>(), static_cast<Float>(-3), Zero<Float>()
                                       ))
                        ),
                    projection.depth(point) - projection.depth(origin), static_cast<Float>(1e-3), L"its depth",
                    LINE_INFO()
                );
            }
            Assert::IsFalse(
                projection.imagePixel(Float2(static_cast<Float>(320), static_cast<Float>(10)), resolution).has_value(),
                L"right of the window", LINE_INFO()
            );
            Assert::IsFalse(
                projection.imagePixel(Float2(static_cast<Float>(10), -Half<Float>()), resolution).has_value(),
                L"above the window", LINE_INFO()
            );
        }

        // Edges that pass behind the camera show up to the near plane; points behind it don't show
        TEST_METHOD(segmentsAreCutOffAtTheNearPlane)
        {
            raytracer::Camera camera;
            camera.setProjection(
                static_cast<Float>(45), Float2(static_cast<Float>(200)), Float2(static_cast<Float>(0.01), Two<Float>())
            );
            camera.setViewMatrix(compileCamera(CameraModel{}));
            const auto projection = ScreenProjection{camera, Size2(200, 200)};

            const auto behind = Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(4), One<Float>());
            const auto ahead = Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
            Assert::IsFalse(projection.toWindow(behind).has_value(), L"behind the camera", LINE_INFO());
            Assert::IsFalse(
                projection.segment(behind, Float4(One<Float>(), Zero<Float>(), static_cast<Float>(5), One<Float>()))
                    .has_value(),
                L"all behind", LINE_INFO()
            );
            const auto cut = projection.segment(behind, ahead);
            Assert::IsTrue(cut.has_value(), L"partly in front", LINE_INFO());
            Assert::AreEqual(
                x(*projection.toWindow(ahead)), x(cut->second), static_cast<Float>(1e-3), L"the end in front stays",
                LINE_INFO()
            );
            Assert::IsTrue(std::isfinite(x(cut->first)) && std::isfinite(y(cut->first)), L"the cut end",
                           LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(100), y(cut->first), static_cast<Float>(1e-2), L"level with the camera", LINE_INFO()
            );
            Assert::IsTrue(
                x(cut->first) > static_cast<Float>(200), L"far right, where the edge leaves the view", LINE_INFO()
            );

            const auto center = projection.toWindow(OneW<Float4>());
            Assert::AreEqual(
                static_cast<Float>(100), x(*center), static_cast<Float>(1e-3), L"the look-at point in the middle",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(100), y(*center), static_cast<Float>(1e-3), L"the look-at point in the middle",
                LINE_INFO()
            );
            Assert::IsTrue(x(*projection.toWindow(ahead)) > static_cast<Float>(100), L"+x to the right", LINE_INFO());
            Assert::IsTrue(
                y(*projection.toWindow(Float4(Zero<Float>(), Half<Float>(), Zero<Float>(), One<Float>())))
                    < static_cast<Float>(100),
                L"+y up", LINE_INFO()
            );

            const auto bounds = projection.windowBounds(primitives::AxisAlignedBoundingBox(
                oneW(Float4(static_cast<Float>(-0.1))), oneW(Float4(static_cast<Float>(0.1)))));
            Assert::IsTrue(
                bounds && x(bounds->first) < static_cast<Float>(100) && x(bounds->second) > static_cast<Float>(100),
                L"around the middle", LINE_INFO()
            );
            Assert::IsFalse(
                projection
                    .windowBounds(
                        primitives::AxisAlignedBoundingBox(
                            Float4(
                                static_cast<Float>(-0.1), static_cast<Float>(-0.1), static_cast<Float>(3), One<Float>()
                            ),
                            Float4(
                                static_cast<Float>(0.1), static_cast<Float>(0.1), static_cast<Float>(3.5), One<Float>()
                            )
                        )
                    )
                    .has_value(),
                L"around the camera", LINE_INFO()
            );
        }
    };
}
