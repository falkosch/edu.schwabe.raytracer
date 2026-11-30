#include "raytracing_tests.h"

#include <raytracing/shading/brdf/VisibleNormalSampler.h>
#include <raytracing/shading/brdf/ggx.h>
#include <raytracing/shading/sampling.h>

namespace raytracer::test {
  TEST_CLASS(VisibleNormalSamplerTest) {
  public:
    TEST_METHOD(laneNormalsMatchTheSingleOnes) {
      const auto N = normalize3(Float4(0.3f, 1.0f, -0.2f, 0.0f));
      const auto offset = sequenceOffset2D(7u);
      // from near the normal to a grazing view, and along the normal itself
      for (const auto &V : {normalize3(Float4(0.2f, 1.0f, 0.1f, 0.0f)), normalize3(Float4(1.0f, 0.1f, 0.4f, 0.0f)), N}) {
        for (const auto alpha : {0.05f, 0.4f, 1.0f}) {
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
              Assert::AreEqual(0.0f, length3(normals[lane] - expected), 2e-5f, L"microfacet normal", LINE_INFO());
              Assert::AreEqual(1.0f, length3(normals[lane]), 1e-5f, L"unit length", LINE_INFO());
              Assert::AreEqual(
                  0.0f, length3(expected - brdf::sampleGGXNormal(N, V, xi, alpha)), 1e-6f, L"sampleGGXNormal",
                  LINE_INFO()
              );
            }
          }
        }
      }
    }
  };
}
