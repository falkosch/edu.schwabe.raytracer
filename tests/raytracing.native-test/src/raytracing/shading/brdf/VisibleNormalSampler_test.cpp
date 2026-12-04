#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/brdf/VisibleNormalSampler.h>
#include <raytracing/shading/brdf/ggx.h>
#include <raytracing/shading/sampling.h>

namespace raytracer::test {
  TEST_CLASS(VisibleNormalSamplerTest) {
  public:
    TEST_METHOD(laneNormalsMatchTheSingleOnes) {
      const auto N = normalize3(Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()));
      const auto offset = sequenceOffset2D(7u);
      // from near the normal to a grazing view, and along the normal itself
      for (const auto &V :
           {normalize3(Float4(static_cast<Float>(0.2), One<Float>(), static_cast<Float>(0.1), Zero<Float>())),
            normalize3(Float4(One<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.4), Zero<Float>())), N}) {
        for (const auto alpha : floatArray({0.05, 0.4, 1.0})) {
          const auto sampler = brdf::VisibleNormalSampler(N, V, alpha);
          for (ASizeT first = 0; first < 64; first += 8) {
            Float8 xiX, xiY;
            sequencePoints2D(offset, first, xiX, xiY);
            Float3 normalsLanes[Float3x8::SIZE_SOA];
            store(sampler.sample(xiX, xiY), normalsLanes);
            Float4 normals[Float3x8::SIZE_SOA];
            for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
              normals[lane] = convert<Float4>(normalsLanes[lane]);
            }
            for (ASizeT lane = 0; lane < 8; ++lane) {
              const auto xi = sequencePoint2D(offset, first + lane);
              const auto expected = sampler.sample(xi);
              Assert::AreEqual(
                  Zero<Float>(), length3(normals[lane] - expected), static_cast<Float>(2e-5), L"microfacet normal",
                  LINE_INFO()
              );
              Assert::AreEqual(
                  One<Float>(), length3(normals[lane]), static_cast<Float>(1e-5), L"unit length", LINE_INFO()
              );
              Assert::AreEqual(
                  Zero<Float>(), length3(expected - brdf::sampleGGXNormal(N, V, xi, alpha)), static_cast<Float>(1e-6),
                  L"sampleGGXNormal", LINE_INFO()
              );
            }
          }
        }
      }
    }
  };
}
