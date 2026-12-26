#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/LightSurface.h>

#include <memory>
#include <numbers>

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

    // The means over a grid of sample values of 1 per the points' density (the glowing area) and of the image's
    // factor per it (the factor's integral), with every point's density and normal checked against densitiesAt
    static void expectSpread(const LightSurface &texture, const LightInfo &light, const double area,
                             const double light_, const wchar_t *const message) {
      constexpr ASizeT Side = 128;
      alignas(YMM_ALIGNMENT) static constexpr Float Lanes[8] = {0, 1, 2, 3, 4, 5, 6, 7};
      auto areaSum = 0.0;
      auto lightSum = 0.0;
      for (ASizeT row = 0; row < Side; ++row) {
        for (ASizeT first = 0; first < Side; first += 8) {
          const auto xiX = (Float8(Lanes) + Float8(static_cast<Float>(first) + Half<Float>()))
                           / Float8(static_cast<Float>(Side));
          const auto xiY = Float8((static_cast<Float>(row) + Half<Float>()) / static_cast<Float>(Side));
          const auto points = texture.samplePoints(light, xiX, xiY);
          Float3x8 normals;
          const auto densities = texture.densitiesAt(light, points.fromCenter, normals);
          const auto factors = texture.factorsAt(light, points.fromCenter, points.normals);
          for (ASizeT lane = 0; lane < 8; ++lane) {
            const auto density = points.densities[lane];
            if (!(density > Zero<Float>())) {
              continue;
            }
            Assert::AreEqual(density, densities[lane], static_cast<Float>(1e-4) * density, message, LINE_INFO());
            Assert::IsTrue(
                dot3(convert<Float4>(aos(normals, lane)), convert<Float4>(aos(points.normals, lane)))
                    > static_cast<Float>(0.999),
                message, LINE_INFO()
            );
            areaSum += 1.0 / density;
            lightSum += factors.peaks[lane] / density;
          }
        }
      }
      const auto perSample = 1.0 / static_cast<double>(Side * Side);
      Assert::AreEqual(area, areaSum * perSample, 0.02 * area, message, LINE_INFO());
      Assert::AreEqual(light_, lightSum * perSample, 0.02 * light_, message, LINE_INFO());
    }

    TEST_METHOD(pointsByTheImagesBrightnessCoverTheGlowingSurface) {
      // The quarters' mean is 0.25. A box of 2 x 4 x 6 glowing from its top (an image), its front (plain) and its
      // left side (an image twice as bright): the areas 12, 8 and 24
      const auto held = quarters();
      const auto &image = *held;
      {
        LightInfo light;
        light.halfExtents = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
        light.emittingFaces =
            LightInfo::faceBit(1, true) | LightInfo::faceBit(2, true) | LightInfo::faceBit(0, false);
        LightSurface texture;
        texture.setImage(LightInfo::faceIndex(1, true), &image, One<Float>());
        texture.setImage(LightInfo::faceIndex(0, false), &image, Two<Float>());
        Assert::IsFalse(texture.spreadsByImages(), L"no table yet", LINE_INFO());
        texture.spreadByImages(light, Zero<Float>());
        Assert::IsTrue(texture.spreadsByImages(), L"a table", LINE_INFO());
        Assert::IsFalse(texture.glowsFromBothSides(), L"a box", LINE_INFO());
        expectSpread(texture, light, 44, 12 * 0.25 + 8 + 24 * 0.5, L"a box");
      }
      {
        // a rectangle glowing from both sides
        LightInfo light;
        light.halfExtents = Float4(One<Float>(), Zero<Float>(), Two<Float>(), Zero<Float>());
        LightSurface texture;
        texture.setImage(LightInfo::faceIndex(1, true), &image, One<Float>());
        texture.spreadByImages(light, Zero<Float>());
        Assert::IsTrue(texture.glowsFromBothSides(), L"both faces emit", LINE_INFO());
        expectSpread(texture, light, 8, 8 * 0.25, L"a rectangle");
      }
      ShapeLightGeometry shape{};
      shape.axis = -OneY<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      {
        LightInfo light;
        shape.kind = ShapeLightKind::Disc;
        shape.radius = Two<Float>();
        light.shape = shape;
        // an even image: the circle's share of the square's light
        HDRImage grey(Size2(16, 16));
        for (ASizeT texel = 0; texel < 256; ++texel) {
          grey[texel] = zeroW(Float4(Half<Float>()));
        }
        LightSurface texture;
        texture.setImage(0, &grey, One<Float>());
        texture.spreadByImages(light, Zero<Float>());
        const auto circle = 4.0 * 3.14159265358979;
        expectSpread(texture, light, circle, 0.5 * circle, L"a disc");
      }
      {
        LightInfo light;
        shape.kind = ShapeLightKind::Tube;
        shape.radius = Half<Float>();
        shape.halfLength = Two<Float>();
        light.shape = shape;
        LightSurface texture;
        texture.setImage(0, &image, One<Float>());
        texture.spreadByImages(light, Zero<Float>());
        const auto side = 2.0 * 3.14159265358979 * 0.5 * 4.0;
        const auto caps = 2.0 * 3.14159265358979 * 0.25;
        expectSpread(texture, light, side + caps, 0.25 * side + caps, L"a tube");
      }
    }

    TEST_METHOD(onlyAnImageOfContrastTakesTheTable) {
      // a quarter of the image glows: the mean of the squares is 4 times the mean's square; a third: 3 times
      LightInfo light;
      light.halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
      light.emittingFaces = LightInfo::faceBit(1, false);
      for (const ASizeT bright : {ASizeT{3}, ASizeT{4}}) {
        HDRImage image(Size2(12, 2));
        for (ASizeT texel = 0; texel < 24; ++texel) {
          image[texel] = texel % 12 < bright ? zeroW(One<Float4>()) : Zero<Float4>();
        }
        LightSurface texture;
        texture.setImage(LightInfo::faceIndex(1, false), &image, One<Float>());
        texture.spreadByImages(light, static_cast<Float>(3.5));
        Assert::AreEqual(bright == 3, texture.spreadsByImages(), L"by its contrast", LINE_INFO());
      }
      // a honeycomb alone has no image to spread by
      LightSurface grid(Infinity<Float>(), Two<Float>());
      grid.spreadByImages(light, Zero<Float>());
      Assert::IsFalse(grid.spreadsByImages(), L"no image", LINE_INFO());
    }

    TEST_METHOD(pointsByTheImagesBrightnessGoToItsBrightPart) {
      // one bright texel of 16 x 16 on a rectangle: the table's points lie in it and its fringe
      HDRImage image(Size2(16, 16));
      for (ASizeT texel = 0; texel < 256; ++texel) {
        image[texel] = Zero<Float4>();
      }
      image[5 * 16 + 3] = zeroW(One<Float4>());
      LightInfo light;
      light.halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
      light.emittingFaces = LightInfo::faceBit(1, false);
      LightSurface texture;
      texture.setImage(LightInfo::faceIndex(1, false), &image, One<Float>());
      texture.spreadByImages(light, Zero<Float>());
      alignas(YMM_ALIGNMENT) static constexpr Float Lanes[8] = {0, 1, 2, 3, 4, 5, 6, 7};
      const auto points = texture.samplePoints(
          light, (Float8(Lanes) + Half<Float8>()) / Float8(static_cast<Float>(8)),
          Float8(static_cast<Float>(0.3))
      );
      for (ASizeT lane = 0; lane < 8; ++lane) {
        const auto at = convert<Float4>(aos(points.fromCenter, lane));
        // u along x, v along z on the lower face: the texel's column 3 and row 5, and a texel around it
        Assert::IsTrue(x(at) >= static_cast<Float>(-0.75) && x(at) <= static_cast<Float>(-0.375), L"column", LINE_INFO());
        Assert::IsTrue(z(at) >= static_cast<Float>(-0.5) && z(at) <= static_cast<Float>(-0.125), L"row", LINE_INFO());
        Assert::IsTrue(points.densities[lane] > Zero<Float>(), L"density", LINE_INFO());
      }
    }

    TEST_METHOD(aTurnedImageTurnsCounterclockwiseAboutItsFacesMiddle) {
      // the quarters on the face at +z of a cube: a quarter turn brings the bottom left texel to the bottom right
      const auto held = quarters();
      const auto &image = *held;
      LightInfo light;
      light.halfExtents = zeroW(One<Float4>());
      LightSurface texture;
      texture.setImage(LightInfo::faceIndex(2, true), &image, One<Float>());
      texture.setRotation(Half<Float>() * Pi<Float>());
      expectFactor(texture, light, point(0.5, -0.5, 1), 0.1, L"the bottom left, now bottom right");
      expectFactor(texture, light, point(0.5, 0.5, 1), 0.2, L"the bottom right, now top right");
      expectFactor(texture, light, point(-0.5, -0.5, 1), 0.3, L"the top left, now bottom left");
      Assert::AreEqual(
          static_cast<Float>(0.25), texture.meanOnFace(image), static_cast<Float>(1e-5), L"its mean", LINE_INFO()
      );
      // an eighth of a turn: the face's corners lie beyond the image
      texture.setRotation(static_cast<Float>(0.25) * Pi<Float>());
      Assert::AreEqual(
          Zero<Float>(), w(texture.factorAt(light, point(0.95, 0.95, 1), OneZ<Float4>())), L"a corner", LINE_INFO()
      );
      Assert::IsTrue(texture.meanOnFace(image) < static_cast<Float>(0.25), L"less of the image", LINE_INFO());
      // the table follows the turned image
      texture.spreadByImages(light, Zero<Float>());
      light.emittingFaces = LightInfo::faceBit(2, true);
      texture.spreadByImages(light, Zero<Float>());
      const auto area = 4.0;
      auto lit = 0.0;
      constexpr int Steps = 256;
      for (auto i = 0; i < Steps; ++i) {
        for (auto j = 0; j < Steps; ++j) {
          lit += w(texture.factorAt(
              light, point(-1 + (2.0 * i + 1) / Steps, -1 + (2.0 * j + 1) / Steps, 1), OneZ<Float4>()
          ));
        }
      }
      expectSpread(texture, light, area, lit * area / (Steps * Steps), L"a turned image");

      // a tube's image turns about its axis: a quarter turn on from -tangentU
      LightSurface around;
      around.setImage(0, &image, One<Float>());
      around.setRotation(Half<Float>() * Pi<Float>());
      LightInfo tube;
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.radius = Half<Float>();
      shape.halfLength = Two<Float>();
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      tube.shape = shape;
      // unturned, a quarter of the way around (at -tangentV, +y) lies in the first half; turned, the image's start
      expectFactor(around, tube, point(-1, 0, 0.5), 0.1, L"the first half a quarter turn on");
    }

    TEST_METHOD(aTubesHoneycombNarrowsItsLightAlongAndAroundItsAxis) {
      const LightSurface grid(Infinity<Float>(), Two<Float>());
      LightInfo tube;
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.radius = Half<Float>();
      shape.halfLength = Two<Float>();
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      tube.shape = shape;
      const auto passed = [&](const Float4 &at, const Float4 &toward) {
        return w(grid.factorAt(tube, at, normalize3(toward)));
      };
      const auto tolerance = static_cast<Float>(1e-5);
      // on the side at +y: all along its normal, half at a slope of a quarter along the axis or around it
      Assert::AreEqual(One<Float>(), passed(point(0, 0.5, 0), point(0, 1, 0)), tolerance, L"along", LINE_INFO());
      Assert::AreEqual(Half<Float>(), passed(point(0, 0.5, 0), point(0.25, 1, 0)), tolerance, L"axis", LINE_INFO());
      Assert::AreEqual(Half<Float>(), passed(point(0, 0.5, 0), point(0, 1, 0.25)), tolerance, L"around", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), passed(point(0, 0.5, 0), point(0.5, 1, 0)), tolerance, L"cut off", LINE_INFO());
      // on the side at +z the normal is z
      Assert::AreEqual(Half<Float>(), passed(point(1, 0, 0.5), point(0, 0.25, 1)), tolerance, L"turned", LINE_INFO());
      // a cap as a disc
      Assert::AreEqual(One<Float>(), passed(point(2, 0.1, 0.1), point(1, 0, 0)), tolerance, L"a cap", LINE_INFO());
      Assert::AreEqual(Half<Float>(), passed(point(2, 0.1, 0.1), point(1, 0.25, 0)), tolerance, L"a cap", LINE_INFO());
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

    // The light that a point of the surface sends in all directions, per a plain surface's: the mean of the factors
    // over directions spread by the cosine to the normal
    static double powerAt(const LightSurface &surface, const LightInfo &light, const Float4 &at, const Float4 &normal) {
      constexpr ASizeT Heights = 512;
      constexpr ASizeT Turns = 16;
      const auto tangent = normalize3(cross3(normal, vectorization::abs(x(normal)) < Half<Float>() ? OneX<Float4>() : OneY<Float4>()));
      const auto bitangent = cross3(normal, tangent);
      auto sum = 0.0;
      for (ASizeT height = 0; height < Heights; ++height) {
        const auto squaredSine = (static_cast<double>(height) + 0.5) / static_cast<double>(Heights);
        for (ASizeT turn = 0; turn < Turns; ++turn) {
          const auto angle = 2.0 * std::numbers::pi * static_cast<double>(turn) / static_cast<double>(Turns);
          const auto toward = tangent * Float4(static_cast<Float>(std::sqrt(squaredSine) * std::cos(angle)))
              + bitangent * Float4(static_cast<Float>(std::sqrt(squaredSine) * std::sin(angle)))
              + normal * Float4(static_cast<Float>(std::sqrt(1.0 - squaredSine)));
          sum += static_cast<double>(w(surface.factorAt(light, at, toward)));
        }
      }
      return sum / static_cast<double>(Heights * Turns);
    }

    TEST_METHOD(aFalloffKeepsTheLightsPower) {
      LightInfo box;
      box.halfExtents = One<Float4>();
      LightInfo tube;
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.radius = Half<Float>();
      shape.halfLength = One<Float>();
      shape.axis = OneX<Float4>();
      shape.tangentU = OneY<Float4>();
      shape.tangentV = OneZ<Float4>();
      tube.shape = shape;
      // a stretched and turned sphere: at the point p of the sphere, with the normal of the inverse scale
      LightInfo form;
      const auto model = MFloat4x4(Two<Float4>() * OneX<Float4>(), OneY<Float4>(), Half<Float4>() * OneZ<Float4>(),
                                   OneW<Float4>());
      form.form = FormLightGeometry::of(std::make_shared<Sphere>(), model);
      Assert::IsTrue(form.form.has_value(), L"a form light", LINE_INFO());
      const auto onSphere = normalize3(point(0.3, 0.8, 0.4));
      const auto onForm = point(0.6, 0.8, 0.2) / Float4(static_cast<Float>(std::sqrt(0.89)));
      const struct {
        const LightInfo &light;
        Float4 at;
        Float4 normal;
        const wchar_t *name;
      } places[] = {
          {box, point(0.2, -1, 0.3), -OneY<Float4>(), L"a box's face"},
          {tube, point(0.3, 0.3, 0.4), point(0, 0.6, 0.8), L"a tube's side"},
          {tube, point(-1, 0.1, 0.2), -OneX<Float4>(), L"a tube's cap"},
          {form, onForm, normalize3(onSphere * point(0.5, 1, 2)), L"a stretched sphere"},
      };
      for (const auto &place : places) {
        for (const auto falloff : {0.5, 1.0, 2.0, 7.0}) {
          const LightSurface surface(Infinity<Float>(), Zero<Float>(), static_cast<Float>(falloff));
          Assert::AreEqual(1.0, powerAt(surface, place.light, place.at, place.normal), 0.005, place.name, LINE_INFO());
          Assert::AreEqual(
              static_cast<Float>(0.5 * falloff + 1), w(surface.factorAt(place.light, place.at, place.normal)),
              static_cast<Float>(2e-3), place.name, LINE_INFO()
          );
          Assert::AreEqual(
              static_cast<Float>(0.5 * falloff + 1), surface.radianceBound(), static_cast<Float>(1e-5), L"the most",
              LINE_INFO()
          );
        }
        // without one the surface is as bright from everywhere, exactly
        const LightSurface even;
        Assert::AreEqual(
            One<Float>(), w(even.factorAt(place.light, place.at, normalize3(place.normal + point(0.3, 0.4, 0.5)))),
            place.name, LINE_INFO()
        );
      }
    }

    TEST_METHOD(aDirectionOfNoLengthMeetsNoForm) {
      // the lanes without a sample: as no number, such a ray would go through all of a mesh's facets
      const auto geometry = FormLightGeometry::of(std::make_shared<Sphere>(), Identity<MFloat4x4>());
      const auto [coordinates, normal, found] = geometry->surfaceAt(point(0, 2, 0), Zero<Float4>());
      Assert::IsFalse(found, L"nothing", LINE_INFO());
      Assert::IsTrue(allTrue(normal == Zero<Float4>()), L"no normal", LINE_INFO());
      const auto met = geometry->surfaceAt(point(0, 2, 0), -OneY<Float4>());
      Assert::IsTrue(met.found && y(met.normal) > static_cast<Float>(0.999), L"its top", LINE_INFO());
      // from inside, the normal of the side the ray meets
      Assert::IsTrue(y(geometry->surfaceAt(Zero<Float4>(), OneY<Float4>()).normal) < 0, L"its inside", LINE_INFO());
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
