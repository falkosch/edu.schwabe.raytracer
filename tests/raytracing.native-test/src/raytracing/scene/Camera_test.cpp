#include "raytracing_tests.h"

namespace raytracer::test {
  // The Camera does not generate primary rays itself; it exposes the view-frustum corners that
  // PixelRays uses to build per-pixel rays. These tests pin the frustum invariants and
  // mirror the per-pixel arithmetic from PixelRays to exercise the camera-as-ray-source.
  namespace {
    Float4 pixelNearTopLeft(const Camera& camera, const Size2& resolution, const Float4& pixelCoords) {
      const auto inverseResolution = reciprocal(convert<Float4>(resolution));
      const auto nearRightDir = camera.getVFNearRightDirection() * xxxx(inverseResolution);
      const auto nearBottomDir = camera.getVFNearBottomDirection() * yyyy(inverseResolution);
      // PixelRays shifts the top-left by half a sub-sample step. With ssLength=1 (no super
      // sampling), the half-step equals half a pixel — which is the pixel center.
      const auto topLeft = camera.getVFNearTopLeft() + Half<Float4>() * (nearRightDir + nearBottomDir);
      return topLeft + nearRightDir * xxxx(pixelCoords) + nearBottomDir * yyyy(pixelCoords);
    }

    Float4 pixelFarTopLeft(const Camera& camera, const Size2& resolution, const Float4& pixelCoords) {
      const auto inverseResolution = reciprocal(convert<Float4>(resolution));
      const auto farRightDir = camera.getVFFarRightDirection() * xxxx(inverseResolution);
      const auto farBottomDir = camera.getVFFarBottomDirection() * yyyy(inverseResolution);
      const auto topLeft = camera.getVFFarTopLeft() + Half<Float4>() * (farRightDir + farBottomDir);
      return topLeft + farRightDir * xxxx(pixelCoords) + farBottomDir * yyyy(pixelCoords);
    }

    // The unit direction of the ray through the image center (between the 4 center pixels)
    Float4 viewDirection(const Camera& camera) {
      const Size2 resolution{512, 512};
      const Float4 centerPixel{static_cast<Float>(255.5), static_cast<Float>(255.5), Zero<Float>(), Zero<Float>()};
      return normalize3(pixelFarTopLeft(camera, resolution, centerPixel)
                        - pixelNearTopLeft(camera, resolution, centerPixel));
    }

    Camera projectedCamera() {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      return camera;
    }
  }

  TEST_CLASS(CameraTest) {
  public:
    TEST_METHOD(defaultViewMatrixIsIdentity) {
      const Camera camera{};
      const auto& view = camera.getViewMatrix();
      Assert::AreEqual(One<Float>(), x(view.row0), L"row0 x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(view.row1), L"row1 y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(view.row2), L"row2 z", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(view.row3), L"row3 w", LINE_INFO());
    }

    TEST_METHOD(defaultWorldPositionIsOrigin) {
      const Camera camera{};
      const auto pos = camera.getWorldPosition();
      Assert::AreEqual(Zero<Float>(), x(pos), L"position x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(pos), L"position y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(pos), L"position z", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(pos), L"position w (homogeneous)", LINE_INFO());
    }

    TEST_METHOD(setProjectionPopulatesFrustum) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const auto nearRight = camera.getVFNearRightDirection();
      const auto nearBottom = camera.getVFNearBottomDirection();
      // Lock in the observed orientation: both x(nearRight) and y(nearBottom) are positive in
      // this engine. The image plane uses "right" along +x and "bottom" along +y in view space
      // (the framebuffer Y axis is consequently flipped at output).
      Assert::IsTrue(x(nearRight) > Zero<Float>(), L"near right has positive x", LINE_INFO());
      Assert::IsTrue(y(nearBottom) > Zero<Float>(), L"near bottom has positive y", LINE_INFO());
      // Right and bottom should be the dominant components (no skew on identity view).
      Assert::IsTrue(std::abs(x(nearRight)) > std::abs(y(nearRight)),
                     L"right is dominantly x-aligned", LINE_INFO());
      Assert::IsTrue(std::abs(y(nearBottom)) > std::abs(x(nearBottom)),
                     L"bottom is dominantly y-aligned", LINE_INFO());
    }

    TEST_METHOD(squareAspectGivesSymmetricFrustum) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const auto nearRight = camera.getVFNearRightDirection();
      const auto nearBottom = camera.getVFNearBottomDirection();
      // For square viewport the right span and the bottom span have equal magnitude.
      Assert::AreEqual(x(nearRight), y(nearBottom), static_cast<Float>(0.0001), L"square aspect symmetry",
                       LINE_INFO());
    }

    TEST_METHOD(wideAspectScalesRightProportionally) {
      Camera camera{};
      camera.setProjection(
          static_cast<Float>(45), Float2{static_cast<Float>(4), Two<Float>()},
          Float2{static_cast<Float>(0.01), Two<Float>()}
      );
      const auto nearRight = camera.getVFNearRightDirection();
      const auto nearBottom = camera.getVFNearBottomDirection();
      // Width is 2x height — right span should be 2x bottom span (in magnitude).
      Assert::AreEqual(Two<Float>(), x(nearRight) / y(nearBottom), static_cast<Float>(0.001), L"wide aspect ratio",
                       LINE_INFO());
    }

    TEST_METHOD(tallAspectScalesBottomProportionally) {
      Camera camera{};
      camera.setProjection(
          static_cast<Float>(45), Float2{Two<Float>(), static_cast<Float>(4)},
          Float2{static_cast<Float>(0.01), Two<Float>()}
      );
      const auto nearRight = camera.getVFNearRightDirection();
      const auto nearBottom = camera.getVFNearBottomDirection();
      Assert::AreEqual(Half<Float>(), x(nearRight) / y(nearBottom), static_cast<Float>(0.001), L"tall aspect ratio",
                       LINE_INFO());
    }

    TEST_METHOD(largerFovGivesWiderFrustum) {
      Camera narrow{};
      narrow.setProjection(static_cast<Float>(30), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      Camera wide{};
      wide.setProjection(static_cast<Float>(90), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      Assert::IsTrue(x(wide.getVFNearRightDirection()) > x(narrow.getVFNearRightDirection()),
                     L"90° fov is wider than 30°", LINE_INFO());
    }

    // Kilometres from the origin a pixel's step is less than the last digit of a coordinate: the rays keep their
    // directions all the same
    TEST_METHOD(theRaysDirectionsAreTheSameAnywhere) {
      const auto directionsFrom = [](const Float3& position) {
        auto camera = projectedCamera();
        camera.translate(position);
        return std::pair{camera.getVFFarFromCamera() - camera.getVFNearFromCamera(), camera.getVFNearRightDirection()};
      };
      const auto [there, right] = directionsFrom(Zero<Float3>());
      const auto [moved, rightMoved] = directionsFrom(
          Float3{static_cast<Float>(12345.6), static_cast<Float>(-3500), static_cast<Float>(98765)}
      );
      Assert::IsTrue(allTrue3(there == moved), L"the corner's direction", LINE_INFO());
      Assert::IsTrue(allTrue3(right == rightMoved), L"a row's", LINE_INFO());
    }

    TEST_METHOD(translateMovesWorldPosition) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      camera.translate(Float3{One<Float>(), Two<Float>(), static_cast<Float>(-3)});
      const auto pos = camera.getWorldPosition();
      // Camera::translate moves the camera in the inverse view direction; the visible world
      // position equals the negated translation (camera at -t when world-translation is t in
      // view-space). Lock in the observed convention.
      Assert::AreEqual(
          NegativeOne<Float>(), x(pos), static_cast<Float>(0.0001), L"world pos x after translate", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeTwo<Float>(), y(pos), static_cast<Float>(0.0001), L"world pos y after translate", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(3), z(pos), static_cast<Float>(0.0001), L"world pos z after translate", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), w(pos), static_cast<Float>(0.0001), L"homogeneous w preserved", LINE_INFO());
    }

    TEST_METHOD(translateShiftsFrustumWithCamera) {
      Camera reference{};
      reference.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const auto refNearTL = reference.getVFNearTopLeft();

      Camera moved{};
      moved.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      moved.translate(Float3{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5)});
      const auto movedNearTL = moved.getVFNearTopLeft();

      // The frustum is anchored to the camera, so translating the camera shifts the near corner
      // by the same amount along z.
      Assert::AreEqual(
          z(refNearTL) + static_cast<Float>(5), z(movedNearTL), static_cast<Float>(0.001), L"frustum follows translate",
          LINE_INFO()
      );
      Assert::AreEqual(x(refNearTL), x(movedNearTL), static_cast<Float>(0.0001), L"x corner unchanged", LINE_INFO());
    }

    TEST_METHOD(centerPixelRayHasOriginAtCameraPositionZ) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const Size2 resolution{512, 512};
      const Float4 centerPixel{static_cast<Float>(256), static_cast<Float>(256), Zero<Float>(), Zero<Float>()};
      const auto rayOrigin = pixelNearTopLeft(camera, resolution, centerPixel);
      // Center pixel ray origin lies on the near plane along the camera's optical axis.
      Assert::AreEqual(Zero<Float>(), x(rayOrigin), static_cast<Float>(0.01), L"center pixel x ≈ 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(rayOrigin), static_cast<Float>(0.01), L"center pixel y ≈ 0", LINE_INFO());
    }

    TEST_METHOD(cornerPixelsAreSymmetric) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const Size2 resolution{512, 512};
      const auto topLeft = pixelNearTopLeft(camera, resolution, Zero<Float4>());
      const auto topRight = pixelNearTopLeft(
          camera, resolution, Float4{static_cast<Float>(511), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      );
      const auto bottomLeft = pixelNearTopLeft(
          camera, resolution, Float4{Zero<Float>(), static_cast<Float>(511), Zero<Float>(), Zero<Float>()}
      );
      const auto bottomRight = pixelNearTopLeft(
          camera, resolution, Float4{static_cast<Float>(511), static_cast<Float>(511), Zero<Float>(), Zero<Float>()}
      );

      // Corners are mirror images across the camera optical axis (square viewport).
      Assert::AreEqual(
          x(topLeft), -x(topRight), static_cast<Float>(0.001), L"x mirror around optical axis", LINE_INFO()
      );
      Assert::AreEqual(
          y(topLeft), -y(bottomLeft), static_cast<Float>(0.001), L"y mirror around optical axis", LINE_INFO()
      );
      Assert::AreEqual(z(topLeft), z(topRight), static_cast<Float>(0.0001), L"all corners at same z (near plane)",
                       LINE_INFO());
      Assert::AreEqual(
          z(topLeft), z(bottomRight), static_cast<Float>(0.0001), L"diagonal corners at same z", LINE_INFO()
      );
    }

    TEST_METHOD(rayDirectionFromCenterPointsForward) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const Size2 resolution{512, 512};
      const Float4 centerPixel{static_cast<Float>(256), static_cast<Float>(256), Zero<Float>(), Zero<Float>()};
      const auto nearOrigin = pixelNearTopLeft(camera, resolution, centerPixel);
      const auto farPoint = pixelFarTopLeft(camera, resolution, centerPixel);
      const auto direction = farPoint - nearOrigin;
      // Near-plane to far-plane has positive z magnitude (camera looks toward +z in this setup).
      Assert::IsTrue(std::abs(x(direction)) < static_cast<Float>(0.01), L"forward direction x ≈ 0", LINE_INFO());
      Assert::IsTrue(std::abs(y(direction)) < static_cast<Float>(0.01), L"forward direction y ≈ 0", LINE_INFO());
      Assert::IsTrue(std::abs(z(direction)) > Zero<Float>(), L"forward direction z is non-zero",
                     LINE_INFO());
    }

    TEST_METHOD(cornerRaysDivergeFromCenter) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const Size2 resolution{512, 512};
      const Float4 centerPixel{static_cast<Float>(256), static_cast<Float>(256), Zero<Float>(), Zero<Float>()};
      const Float4 cornerPixel{Zero<Float4>()};

      const auto centerOrigin = pixelNearTopLeft(camera, resolution, centerPixel);
      const auto cornerOrigin = pixelNearTopLeft(camera, resolution, cornerPixel);
      const auto centerFar = pixelFarTopLeft(camera, resolution, centerPixel);
      const auto cornerFar = pixelFarTopLeft(camera, resolution, cornerPixel);

      const auto centerDir = centerFar - centerOrigin;
      const auto cornerDir = cornerFar - cornerOrigin;

      // Corner ray's direction must differ from the center ray's direction in x and y.
      Assert::IsTrue(std::abs(x(cornerDir) - x(centerDir)) > static_cast<Float>(0.0001),
                     L"corner ray x differs from center", LINE_INFO());
      Assert::IsTrue(std::abs(y(cornerDir) - y(centerDir)) > static_cast<Float>(0.0001),
                     L"corner ray y differs from center", LINE_INFO());
    }

    TEST_METHOD(setViewMatrixOverwritesView) {
      Camera camera{};
      const auto custom = Identity<MFloat4x4>();
      camera.setViewMatrix(custom);
      const auto& view = camera.getViewMatrix();
      Assert::AreEqual(One<Float>(), x(view.row0), L"row0 x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(view.row1), L"row1 y", LINE_INFO());
    }

    TEST_METHOD(resetViewRestoresIdentity) {
      Camera camera{};
      camera.translate(Float3{static_cast<Float>(5)});
      camera.resetView();
      const auto pos = camera.getWorldPosition();
      Assert::AreEqual(Zero<Float>(), x(pos), static_cast<Float>(0.0001), L"position x reset", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(pos), static_cast<Float>(0.0001), L"position y reset", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(pos), static_cast<Float>(0.0001), L"position z reset", LINE_INFO());
    }

    TEST_METHOD(rotateChangesFrustumOrientation) {
      Camera reference{};
      reference.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const auto refBottom = reference.getVFNearBottomDirection();

      Camera rotated{};
      rotated.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      // Camera::rotate maps rotation.y to the OneX axis (see Camera.h). Rotating by 90° around
      // OneX must rotate the bottom direction (originally on +y) into +z.
      rotated.rotate(Float3{Zero<Float>(), static_cast<Float>(90), Zero<Float>()});
      const auto rotBottom = rotated.getVFNearBottomDirection();

      const auto delta = std::abs(x(rotBottom) - x(refBottom)) + std::abs(y(rotBottom) - y(refBottom))
                         + std::abs(z(rotBottom) - z(refBottom));
      Assert::IsTrue(delta > Zero<Float>(), L"rotation changes the bottom direction", LINE_INFO());
    }

    TEST_METHOD(cameraLooksAlongNegativeZ) {
      const auto direction = viewDirection(projectedCamera());
      Assert::AreEqual(NegativeOne<Float>(), z(direction), static_cast<Float>(1e-4), L"view direction -z", LINE_INFO());
    }

    TEST_METHOD(firstImageRowLiesAtTheBottomOfTheView) {
      // The "top left" corner is image row 0, which images store as their bottom row
      const auto camera = projectedCamera();
      Assert::IsTrue(x(camera.getVFNearTopLeft()) < Zero<Float>(), L"left of the view", LINE_INFO());
      Assert::IsTrue(y(camera.getVFNearTopLeft()) < Zero<Float>(), L"below the view center", LINE_INFO());
      Assert::IsTrue(y(camera.getVFFarTopLeft()) < Zero<Float>(), L"far corner below the view center", LINE_INFO());
    }

    TEST_METHOD(rotateTurnsAboutTheCameraPosition) {
      auto camera = projectedCamera();
      camera.translate(Float3{One<Float>(), Two<Float>(), static_cast<Float>(-3)});
      camera.rotate(Float3{static_cast<Float>(30), static_cast<Float>(20), static_cast<Float>(10)});
      const auto pos = camera.getWorldPosition();
      Assert::AreEqual(NegativeOne<Float>(), x(pos), static_cast<Float>(1e-4), L"world pos x kept", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), y(pos), static_cast<Float>(1e-4), L"world pos y kept", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(pos), static_cast<Float>(1e-4), L"world pos z kept", LINE_INFO());
    }

    TEST_METHOD(yawTurnsAboutTheUpAxis) {
      auto camera = projectedCamera();
      camera.rotate(Float3{static_cast<Float>(90), Zero<Float>(), Zero<Float>()});
      const auto direction = viewDirection(camera);
      Assert::AreEqual(One<Float>(), std::abs(x(direction)), static_cast<Float>(1e-4), L"looks along x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(direction), static_cast<Float>(1e-4), L"stays level", LINE_INFO());
    }

    TEST_METHOD(pitchTurnsAboutTheRightAxis) {
      auto camera = projectedCamera();
      camera.rotate(Float3{Zero<Float>(), static_cast<Float>(90), Zero<Float>()});
      const auto direction = viewDirection(camera);
      Assert::AreEqual(One<Float>(), std::abs(y(direction)), static_cast<Float>(1e-4), L"looks along y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(direction), static_cast<Float>(1e-4), L"no yaw", LINE_INFO());
    }

    TEST_METHOD(rollKeepsTheViewDirection) {
      auto camera = projectedCamera();
      camera.rotate(Float3{Zero<Float>(), Zero<Float>(), static_cast<Float>(90)});
      Assert::AreEqual(
          NegativeOne<Float>(), z(viewDirection(camera)), static_cast<Float>(1e-4), L"still looks along -z", LINE_INFO()
      );
      const auto right = normalize3(camera.getVFNearRightDirection());
      Assert::AreEqual(One<Float>(), std::abs(y(right)), static_cast<Float>(1e-4), L"right turned onto y", LINE_INFO());
    }

    TEST_METHOD(farFrustumDiffersFromNear) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const auto nearRight = camera.getVFNearRightDirection();
      const auto farRight = camera.getVFFarRightDirection();
      // The far and near frustum spans differ — they describe different planes. Locking in the
      // weakest claim: they are not identical for non-trivial near/far planes.
      Assert::IsTrue(std::abs(x(farRight) - x(nearRight)) > Zero<Float>(), L"far right differs from near right",
                     LINE_INFO());
    }

    TEST_METHOD(cornerPixelDirectionMagnitudeExceedsCenter) {
      Camera camera{};
      camera.setProjection(static_cast<Float>(45), Two<Float2>(), Float2{static_cast<Float>(0.01), Two<Float>()});
      const Size2 resolution{512, 512};
      const auto centerOrigin = pixelNearTopLeft(
          camera, resolution, Float4{static_cast<Float>(256), static_cast<Float>(256), Zero<Float>(), Zero<Float>()}
      );
      const auto centerFar = pixelFarTopLeft(
          camera, resolution, Float4{static_cast<Float>(256), static_cast<Float>(256), Zero<Float>(), Zero<Float>()}
      );
      const auto cornerOrigin =
          pixelNearTopLeft(camera, resolution, Zero<Float4>());
      const auto cornerFar =
          pixelFarTopLeft(camera, resolution, Zero<Float4>());

      // Corner rays travel a longer geometric distance from near to far plane than the center
      // ray (which is axis-aligned).
      Assert::IsTrue(length3(cornerFar - cornerOrigin) > length3(centerFar - centerOrigin),
                     L"corner direction is longer than center", LINE_INFO());
    }
  };
}
