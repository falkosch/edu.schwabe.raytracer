#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SphereLightCap.h>
#include <raytracing/shading/sampling.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SphereLightCapTest) {
    // A sphere light of radius 0.5 centered 2 away from the origin, off the axes
    static LightInfo light() {
      LightInfo value{};
      value.position = Float4(static_cast<Float>(1.2), One<Float>(), static_cast<Float>(-1.3), One<Float>());
      value.radius = Half<Float>();
      return value;
    }

  public:
    TEST_METHOD(samplePointsLieOnTheVisibleCap) {
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      for (ASizeT i = 0; i < 256; ++i) {
        const auto toPoint = cap.samplePoint(sequencePoint2D(3u, i));
        const auto normal = (toPoint - (sphere.position - OneW<Float4>())) / sphere.radius;
        Assert::AreEqual(One<Float>(), length3(normal), static_cast<Float>(1e-4), L"on the sphere", LINE_INFO());
        // the cap's rim is where the direction grazes the sphere
        Assert::IsTrue(dot3(normal, toPoint) <= static_cast<Float>(1e-4), L"on the side facing the point", LINE_INFO());
      }
    }

    TEST_METHOD(xiZeroIsTheNearestPoint) {
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto toPoint = cap.samplePoint(Zero<Float4>());
      const auto toCenter = sphere.position - OneW<Float4>();
      const auto expected = toCenter - normalize3(toCenter) * sphere.radius;
      Assert::AreEqual(
          Zero<Float>(), length3(toPoint - expected), static_cast<Float>(1e-5), L"the point closest to the origin",
          LINE_INFO()
      );
    }

    TEST_METHOD(solidAnglePdfIntegratesToOne) {
      // over the directions within asin(r / d) of the center, each to the near side of the sphere
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto toCenter = sphere.position - OneW<Float4>();
      const auto maxAngle = std::asin(static_cast<double>(sphere.radius / cap.centerDistance));
      constexpr int Steps = 2000;
      auto integral = 0.0;
      for (auto i = 0; i < Steps; ++i) {
        const auto angle = maxAngle * (i + 0.5) / Steps;
        for (auto j = 0; j < 64; ++j) {
          const auto around = 2.0 * Pi<double>() * (j + 0.5) / 64;
          const auto L = normalize3(
              cap.w * static_cast<Float>(std::cos(angle))
              + (cap.u * static_cast<Float>(std::cos(around)) + cap.v * static_cast<Float>(std::sin(around)))
                    * static_cast<Float>(std::sin(angle))
          );
          const auto along = dot3(toCenter, L);
          const auto squared = sqr(sphere.radius) - (dot3(toCenter, toCenter) - sqr(along));
          const auto distance = along - std::sqrt(std::max(squared, Zero<Float>()));
          integral += static_cast<double>(cap.solidAnglePdf(L * distance)) * std::sin(angle);
        }
      }
      integral *= maxAngle / Steps * 2.0 * Pi<double>() / 64;
      Assert::AreEqual(1.0, integral, 0.01, L"a density", LINE_INFO());
    }

    TEST_METHOD(solidAnglePdfIsTheDensityOfThePoints) {
      // the mean of 1 / pdf over the sampled points is the solid angle they cover, the cap's 2 pi (1 - cos)
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      constexpr ASizeT Samples = 1 << 14;
      auto sum = 0.0;
      for (ASizeT i = 0; i < Samples; ++i) {
        sum += 1.0 / static_cast<double>(cap.solidAnglePdf(cap.samplePoint(sequencePoint2D(9u, i))));
      }
      const auto cosine = std::sqrt(1.0 - sqr(static_cast<double>(sphere.radius / cap.centerDistance)));
      Assert::AreEqual(2.0 * Pi<double>() * (1.0 - cosine), sum / Samples, 0.01 * 2.0 * Pi<double>() * (1.0 - cosine),
                       L"the cap's solid angle", LINE_INFO());
    }

    TEST_METHOD(solidAnglePdfIsZeroOffTheCap) {
      // the sphere's far side
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto toCenter = sphere.position - OneW<Float4>();
      const auto farSide = toCenter + normalize3(toCenter) * sphere.radius;
      Assert::AreEqual(Zero<Float>(), cap.solidAnglePdf(farSide), L"not sampled", LINE_INFO());
    }

    TEST_METHOD(centerPointIsTheSamplePointOfZero) {
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto center = cap.centerPoint();
      Assert::AreEqual(
          Zero<Float>(), length3(center - cap.samplePoint(Zero<Float4>())), static_cast<Float>(1e-6), L"xi = 0",
          LINE_INFO()
      );
      Assert::AreEqual(
          cap.centerDistance - sphere.radius, length3(center), static_cast<Float>(1e-6), L"the closest point",
          LINE_INFO()
      );
    }

    TEST_METHOD(lanePointsAndDensitiesMatchTheSingleOnes) {
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto offset = sequenceOffset2D(3u);
      for (ASizeT first = 0; first < 64; first += 8) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto toPoints = cap.samplePoints(xiX, xiY);
        Float3 pointsLanes[Float3x8::SIZE_SOA];
        store(toPoints, pointsLanes);
        Float4 points[Float3x8::SIZE_SOA];
        for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
          points[lane] = convert<Float4>(pointsLanes[lane]);
        }
        alignas(YMM_ALIGNMENT) Float pdfs[8];
        store(cap.solidAnglePdf(toPoints), pdfs);
        for (ASizeT lane = 0; lane < 8; ++lane) {
          const auto expected = cap.samplePoint(sequencePoint2D(offset, first + lane));
          Assert::AreEqual(
              Zero<Float>(), length3(points[lane] - expected), static_cast<Float>(1e-5), L"point", LINE_INFO()
          );
          const auto expectedPdf = cap.solidAnglePdf(expected);
          Assert::AreEqual(expectedPdf, pdfs[lane], static_cast<Float>(1e-3) * expectedPdf, L"density", LINE_INFO());
        }
      }
    }

    TEST_METHOD(laneDensityIsZeroOffTheCap) {
      const auto sphere = light();
      const auto cap = SphereLightCap(sphere, OneW<Float4>());
      const auto toCenter = sphere.position - OneW<Float4>();
      const auto farSide = toCenter + normalize3(toCenter) * sphere.radius;
      Assert::AreEqual(
          Zero<Float>(), x1(cap.solidAnglePdf(Float3x8(convert<Float3>(farSide)))), L"not sampled", LINE_INFO()
      );
    }
  };
}
