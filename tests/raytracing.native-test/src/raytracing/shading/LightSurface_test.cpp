#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/LightSurface.h>

#include <memory>

namespace raytracer::test {
  TEST_CLASS(LightSurfaceTest) {
    // An image of 2 x 2 greys: 0.1 at the bottom left, 0.2 at the bottom right, 0.3 and 0.4 above them
    static std::unique_ptr<HDRImage> quarters() {
      auto image = std::make_unique<HDRImage>(Size2(2, 2));
      for (ASizeT texel = 0; texel < 4; ++texel) {
        (*image)[texel] = zeroW(Float4(static_cast<Float>(0.1) * static_cast<Float>(texel + 1)));
      }
      return image;
    }

    static Float4 point(const double x, const double y, const double z) {
      return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>());
    }

    static void expectFactor(const LightSurface &texture, const LightInfo &light, const Float4 &at,
                             const double expected, const wchar_t *const message) {
      const auto factor = texture.factorAt(light, at, OneY<Float4>());
      Assert::AreEqual(static_cast<Float>(expected), w(factor), static_cast<Float>(1e-5), message, LINE_INFO());
      Assert::IsTrue(allTrue3(zeroW(factor) == zeroW(One<Float4>())), L"a grey image has no colour", LINE_INFO());
    }

  public:
    TEST_METHOD(aBoxLightsFacesShowTheirImagesUprightFromOutside) {
      // a box of 2 x 4 x 6: the texels' centers lie a quarter of a face's size from its edges
      const auto held = quarters();
      const auto &image = *held;
      LightInfo light;
      light.halfExtents = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
      struct Face {
        ASizeT index;
        Float4 bottomLeft, bottomRight, topLeft;
      };
      // seen from outside: the bottom left, the bottom right and the top left texel's centers
      const Face faces[] = {
          {LightInfo::faceIndex(2, true), point(-0.5, -1, 3), point(0.5, -1, 3), point(-0.5, 1, 3)},
          {LightInfo::faceIndex(2, false), point(0.5, -1, -3), point(-0.5, -1, -3), point(0.5, 1, -3)},
          {LightInfo::faceIndex(0, true), point(1, -1, 1.5), point(1, -1, -1.5), point(1, 1, 1.5)},
          {LightInfo::faceIndex(0, false), point(-1, -1, -1.5), point(-1, -1, 1.5), point(-1, 1, -1.5)},
          {LightInfo::faceIndex(1, true), point(-0.5, 2, 1.5), point(0.5, 2, 1.5), point(-0.5, 2, -1.5)},
          {LightInfo::faceIndex(1, false), point(-0.5, -2, -1.5), point(0.5, -2, -1.5), point(-0.5, -2, 1.5)},
      };
      for (const auto &face : faces) {
        LightSurface texture;
        texture.setImage(face.index, &image, One<Float>());
        expectFactor(texture, light, face.bottomLeft, 0.1, L"bottom left");
        expectFactor(texture, light, face.bottomRight, 0.2, L"bottom right");
        expectFactor(texture, light, face.topLeft, 0.3, L"top left");
        // the other faces glow plainly
        for (const auto &other : faces) {
          if (other.index != face.index) {
            expectFactor(texture, light, other.bottomLeft, 1, L"a face without an image");
          }
        }
      }
    }

    TEST_METHOD(aTurnedBoxLightsImageTurnsWithIt) {
      // the box's x axis along the world's z: the face at its +z looks along the world's -x
      const auto held = quarters();
      const auto &image = *held;
      LightInfo light;
      light.halfExtents = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
      light.orientation = MFloat4x4(
          Float4(0, 0, -1, 0), Float4(0, 1, 0, 0), Float4(1, 0, 0, 0), Float4(0, 0, 0, 1)
      );
      LightSurface texture;
      texture.setImage(LightInfo::faceIndex(2, true), &image, One<Float>());
      // the orientation's columns are the axes: x = (0, 0, 1), z = (-1, 0, 0)
      expectFactor(texture, light, point(-3, -1, -0.5), 0.1, L"bottom left");
      expectFactor(texture, light, point(-3, -1, 0.5), 0.2, L"bottom right");
    }

    TEST_METHOD(aRectanglesImageIsItsEmittingFaces) {
      // no extent along y: both sides show the image of the face at +y, or of the one at -y where only that emits
      const auto held = quarters();
      const auto &image = *held;
      LightInfo light;
      light.halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
      LightSurface texture;
      texture.setImage(LightInfo::faceIndex(1, true), &image, Two<Float>());
      expectFactor(texture, light, point(-0.5, 0, 0.5), 0.2, L"twice the bottom left");
      expectFactor(texture, light, point(0.5, 0, -0.5), 0.8, L"twice the top right");
      light.emittingFaces = LightInfo::faceBit(1, false);
      expectFactor(texture, light, point(-0.5, 0, 0.5), 1, L"the lower face has no image");
      texture.setImage(LightInfo::faceIndex(1, false), &image, One<Float>());
      expectFactor(texture, light, point(-0.5, 0, -0.5), 0.1, L"the lower face's bottom left, seen from below");
      expectFactor(texture, light, point(-0.5, 0, 0.5), 0.3, L"its top left");
    }

    TEST_METHOD(aDiscsImageLiesInItsSquareAndATubesAroundItsSide) {
      const auto held = quarters();
      const auto &image = *held;
      LightSurface texture;
      texture.setImage(0, &image, One<Float>());
      LightInfo disc;
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Disc;
      shape.radius = Two<Float>();
      shape.axis = -OneY<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      disc.shape = shape;
      // u along tangentU, v along tangentV (-x)
      expectFactor(texture, disc, point(1, 0, -1), 0.1, L"the disc's bottom left");
      expectFactor(texture, disc, point(1, 0, 1), 0.2, L"its bottom right");
      expectFactor(texture, disc, point(-1, 0, -1), 0.3, L"its top left");

      LightInfo tube;
      shape.kind = ShapeLightKind::Tube;
      shape.radius = Half<Float>();
      shape.halfLength = Two<Float>();
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      tube.shape = shape;
      // u a quarter of the way around from -tangentU: at -tangentV (+y); three quarters: at +tangentV
      expectFactor(texture, tube, point(-1, 0.5, 0), 0.1, L"the tube's first half, its lower end");
      expectFactor(texture, tube, point(1, 0.5, 0), 0.3, L"its upper end");
      expectFactor(texture, tube, point(-1, -0.5, 0), 0.2, L"its second half");
      expectFactor(texture, tube, point(2, 0.2, 0.1), 1, L"a cap glows plainly");
      expectFactor(texture, tube, point(-2, 0.2, 0.1), 1, L"the other cap too");
    }

    TEST_METHOD(aHoneycombNarrowsTheLightByItsDirection) {
      // a slope of 2: nothing beyond atan(1 / 2) from a face's normal along a side
      const LightSurface grid(Infinity<Float>(), Two<Float>());
      LightInfo box;
      box.halfExtents = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
      const auto passed = [&](const LightInfo &light, const Float4 &at, const Float4 &toward) {
        return w(grid.factorAt(light, at, normalize3(toward)));
      };
      const auto tolerance = static_cast<Float>(1e-5);
      Assert::AreEqual(One<Float>(), passed(box, point(1, 0.3, 0.2), point(1, 0, 0)), tolerance, L"along +x", LINE_INFO());
      Assert::AreEqual(One<Float>(), passed(box, point(0, -2, 0.2), point(0, -1, 0)), tolerance, L"along -y", LINE_INFO());
      // slopes of 0.25 and 0.1 along the face's sides: (1 - 0.5) (1 - 0.2)
      Assert::AreEqual(
          static_cast<Float>(0.4), passed(box, point(0.1, 0.3, 3), point(0.25, -0.1, 1)), tolerance, L"the cells' shares",
          LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.4), passed(box, point(0.1, 2, 0.3), point(-0.1, 1, 0.25)), tolerance, L"on the top",
          LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), passed(box, point(0.1, 0.3, 3), point(0.6, 0, 1)), tolerance, L"beyond the cut-off", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), passed(box, point(0.1, 0.3, 3), point(1, 0, 0)), tolerance, L"along the face", LINE_INFO()
      );

      LightInfo disc;
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Disc;
      shape.radius = Two<Float>();
      shape.axis = -OneY<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      disc.shape = shape;
      Assert::AreEqual(
          static_cast<Float>(0.4), passed(disc, point(0.5, 0, 0.5), point(0.25, -1, 0.1)), tolerance, L"a disc's",
          LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.4), passed(disc, point(0.5, 0, 0.5), point(0.25, 1, 0.1)), tolerance,
          L"a two-sided one's back alike", LINE_INFO()
      );
      shape.kind = ShapeLightKind::Tube;
      LightInfo tube;
      tube.shape = shape;
      Assert::AreEqual(
          One<Float>(), passed(tube, point(2, 0, 0), point(1, 0.2, 5)), tolerance, L"a tube has none", LINE_INFO()
      );
    }

    TEST_METHOD(anImagesMeanCountsItsValuesUpToTheMost) {
      HDRImage image(Size2(4, 4));
      for (ASizeT texel = 0; texel < 16; ++texel) {
        // the corners 4, the rest 0.5; a corner texel's center lies outside the disc
        const auto corner = (texel % 4 == 0 || texel % 4 == 3) && (texel / 4 == 0 || texel / 4 == 3);
        image[texel] = zeroW(Float4(corner ? static_cast<Float>(4) : Half<Float>()));
      }
      const auto tolerance = static_cast<Float>(1e-5);
      Assert::AreEqual(
          static_cast<Float>((4 * 4 + 12 * 0.5) / 16), LightSurface::meanOf(image, false, Infinity<Float>()), tolerance,
          L"over the image", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), LightSurface::meanOf(image, true, Infinity<Float>()), tolerance, L"over its disc", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>((4 * 1 + 12 * 0.5) / 16), LightSurface::meanOf(image, false, One<Float>()), tolerance,
          L"a transmission is at most 1", LINE_INFO()
      );
      image[5] = Float4(std::numeric_limits<Float>::quiet_NaN());
      Assert::AreEqual(
          static_cast<Float>((4 * 4 + 11 * 0.5) / 16), LightSurface::meanOf(image, false, Infinity<Float>()), tolerance,
          L"no number counts as black", LINE_INFO()
      );
    }

    TEST_METHOD(itKnowsItsBoundAndWhetherItHasColours) {
      const auto held = quarters();
      const auto &grey = *held;
      LightSurface texture;
      Assert::AreEqual(One<Float>(), texture.radianceBound(), L"plain", LINE_INFO());
      Assert::IsFalse(texture.isColored(), L"no image, no colour", LINE_INFO());
      texture.setImage(0, &grey, One<Float>());
      Assert::AreEqual(One<Float>(), texture.radianceBound(), L"a plain face's 1", LINE_INFO());
      texture.setImage(0, &grey, static_cast<Float>(5));
      Assert::AreEqual(Two<Float>(), texture.radianceBound(), static_cast<Float>(1e-5), L"5 x 0.4", LINE_INFO());
      Assert::IsFalse(texture.isColored(), L"greys", LINE_INFO());

      HDRImage red(Size2(1, 1));
      red[0] = Float4(static_cast<Float>(0.5), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>());
      texture.setImage(3, &red, One<Float>());
      Assert::IsTrue(texture.isColored(), L"an image of colours", LINE_INFO());
      LightInfo light;
      light.halfExtents = One<Float4>();
      const auto factor = texture.factorAt(light, point(0.2, 1, 0.3), OneY<Float4>());
      Assert::AreEqual(Half<Float>(), w(factor), static_cast<Float>(1e-6), L"its largest channel", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(factor), static_cast<Float>(1e-6), L"red per that", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(factor), static_cast<Float>(1e-6), L"green per that", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(factor), static_cast<Float>(1e-6), L"no blue", LINE_INFO());
    }
  };
}
