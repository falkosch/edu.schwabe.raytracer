#include "raytracing_tests.h"

#include <raytracing/shading/PhotometricSolid.h>

namespace raytracer::test {
  TEST_CLASS(PhotometricSolidTest) {
    static Float4 halves() {
      return Float4(static_cast<Float>(0.4), static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>());
    }

    // The area seen along the direction (u, axis, v), normalized
    static Float area(const PhotometricSolid &solid, const double u, const double axis, const double v) {
      const auto length = std::sqrt(u * u + axis * axis + v * v);
      return x1(solid.projectedAreas(Float8(static_cast<Float>(u / length)), Float8(static_cast<Float>(axis / length)),
                                     Float8(static_cast<Float>(v / length))));
    }

    static constexpr auto Tolerance = static_cast<Float>(1e-5);

  public:
    TEST_METHOD(aBoxShowsItsFacesByTheirCosines) {
      const auto solid = PhotometricSolid::of(PhotometricSolidKind::Box, halves());
      Assert::AreEqual(static_cast<Float>(0.08), area(solid, 1, 0, 0), Tolerance, L"across u: 0.2 x 0.4", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.32), area(solid, 0, -1, 0), Tolerance, L"along the axis: 0.8 x 0.4",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.16), area(solid, 0, 0, 1), Tolerance, L"across v: 0.8 x 0.2", LINE_INFO());
      Assert::AreEqual(static_cast<Float>((0.08 + 0.32 + 0.16) / std::sqrt(3.0)), area(solid, 1, -1, 1), Tolerance,
                       L"along the diagonal: all three", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.32), solid.referenceArea, Tolerance, L"its reference", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.08), solid.leastArea, Tolerance, L"its smallest face", LINE_INFO());
    }

    TEST_METHOD(aSpheroidShowsAnEllipse) {
      const auto radius = static_cast<Float>(0.3);
      const auto sphere = PhotometricSolid::of(PhotometricSolidKind::Ellipsoid, zeroW(Float4(radius)));
      const auto disc = Pi<Float>() * radius * radius;
      Assert::AreEqual(disc, area(sphere, 0, 1, 0), Tolerance, L"a sphere along its axis", LINE_INFO());
      Assert::AreEqual(disc, area(sphere, 0.3, -0.5, 0.8), Tolerance, L"and from anywhere", LINE_INFO());
      Assert::AreEqual(disc, sphere.leastArea, Tolerance, L"so its least", LINE_INFO());
      const auto spheroid = PhotometricSolid::of(PhotometricSolidKind::Ellipsoid, halves());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.08), area(spheroid, 0, 1, 0), Tolerance, L"along the axis",
                       LINE_INFO());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.02), area(spheroid, 1, 0, 0), Tolerance, L"along u",
                       LINE_INFO());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.02), spheroid.leastArea, Tolerance, L"its least",
                       LINE_INFO());
    }

    TEST_METHOD(aCylinderShowsItsCapAndItsSide) {
      const auto standing = PhotometricSolid::of(PhotometricSolidKind::Cylinder, halves());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.08), area(standing, 0, 1, 0), Tolerance, L"its cap",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.08), area(standing, 1, 0, 0), Tolerance,
                       L"its side along u: its height times its width across", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.16), area(standing, 0, 0, 1), Tolerance, L"along v", LINE_INFO());
      Assert::AreEqual(static_cast<Float>((3.14159265358979 * 0.08 + 0.08) / std::sqrt(2.0)),
                       area(standing, 1, 1, 0), Tolerance, L"both at 45 degrees", LINE_INFO());

      // lying: its axis along u or v, a rectangle along the light's axis
      const auto alongLength = PhotometricSolid::of(PhotometricSolidKind::CylinderAlongLength, halves());
      Assert::AreEqual(static_cast<Float>(0.32), alongLength.referenceArea, Tolerance, L"0.8 long, 0.4 across",
                       LINE_INFO());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.02), area(alongLength, 1, 0, 0), Tolerance, L"its cap",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.16), area(alongLength, 0, 0, 1), Tolerance, L"its side from beside",
                       LINE_INFO());
      const auto alongWidth = PhotometricSolid::of(PhotometricSolidKind::CylinderAlongWidth, halves());
      Assert::AreEqual(static_cast<Float>(0.32), alongWidth.referenceArea, Tolerance, L"0.4 long, 0.8 across",
                       LINE_INFO());
      Assert::AreEqual(Pi<Float>() * static_cast<Float>(0.04), area(alongWidth, 0, 0, 1), Tolerance, L"its cap",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.08), area(alongWidth, 1, 0, 0), Tolerance, L"its side from beside",
                       LINE_INFO());
    }
  };
}
