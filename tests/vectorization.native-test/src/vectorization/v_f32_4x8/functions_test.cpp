#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_4x8_FunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2, 2 - 0.5 i)
    static v_f32_4x8 sample() {
      return v_f32_4x8(
          v_f32_8(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f),
          v_f32_8(0.0f, -2.0f, -4.0f, -6.0f, -8.0f, -10.0f, -12.0f, -14.0f),
          v_f32_8(0.5f, -0.5f, -3.5f, -8.5f, -15.5f, -24.5f, -35.5f, -48.5f),
          v_f32_8(2.0f, 1.5f, 1.0f, 0.5f, 0.0f, -0.5f, -1.0f, -1.5f)
      );
    }

    static v_f32_4 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_32>(lane);
      return v_f32_4(1.0f + f, -2.0f * f, 0.5f - f * f, 2.0f - 0.5f * f);
    }

    static void areEqual(const v_f32_4 &expected, const v_f32_4 &actual, const Float_32 tolerance = 0.0f) {
      for (ASizeT i = 0; i < v_f32_4::SIZE; ++i) {
        Assert::AreEqual(expected[i], actual[i], tolerance, L"component mismatch", LINE_INFO());
      }
    }

    // Compares each lane's vector of actual with what single(lane) gives for the aos vectors
    template <typename Single>
    static void forEachLane(const v_f32_4x8 &actual, const Float_32 tolerance, Single single) {
      v_f32_4 stored[v_f32_4x8::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_4x8::SIZE_SOA; ++lane) {
        areEqual(single(lane), stored[lane], tolerance);
      }
    }

    template <typename Single>
    static void forEachLane(const v_f32_8 &actual, const Float_32 tolerance, Single single) {
      alignas(YMM_ALIGNMENT) Float_32 stored[v_f32_8::SIZE];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_8::SIZE; ++lane) {
        Assert::AreEqual(single(lane), stored[lane], tolerance, L"lane mismatch", LINE_INFO());
      }
    }

    static v_f32_4x8 other() {
      return v_f32_4x8(
          v_f32_8(0.25f), v_f32_8(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f), v_f32_8(-1.0f), v_f32_8(0.5f)
      );
    }

    static v_f32_4 otherVector(const ASizeT lane) {
      return v_f32_4(0.25f, static_cast<Float_32>(lane), -1.0f, 0.5f);
    }

    static v_f32_8 scales() {
      return v_f32_8(0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f);
    }

    static Float_32 scaleOf(const ASizeT lane) {
      return 0.5f + 0.5f * static_cast<Float_32>(lane);
    }

  public:
    TEST_METHOD(dotIsEachLanesDotProduct) {
      forEachLane(dot(sample(), other()), 1e-4f, [](const ASizeT lane) {
        return dot(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(dotWithOneVectorTakesItInEveryLane) {
      const auto single = v_f32_4(0.3f, -0.4f, 0.5f, -0.6f);
      forEachLane(dot(sample(), single), 1e-4f, [&](const ASizeT lane) {
        return dot(sampleVector(lane), single);
      });
    }

    TEST_METHOD(lengthsAreEachLanesLengths) {
      forEachLane(length(sample()), 1e-4f, [](const ASizeT lane) {
        return length(sampleVector(lane));
      });
      forEachLane(rlength(sample()), 1e-3f, [](const ASizeT lane) {
        return 1.0f / length(sampleVector(lane));
      });
      forEachLane(distance(sample(), other()), 1e-4f, [](const ASizeT lane) {
        return distance(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(normalizeScalesEachLaneToUnitLength) {
      const auto actual = normalize(sample());
      forEachLane(actual, 1e-6f, [](const ASizeT lane) {
        return normalize(sampleVector(lane));
      });
      forEachLane(length(actual), 1e-6f, [](const ASizeT) {
        return 1.0f;
      });
    }

    TEST_METHOD(reflectMirrorsEachLanesVector) {
      const auto normals = normalize(other());
      forEachLane(reflect(sample(), normals), 1e-4f, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
      forEachLane(reflect(sample(), normals, dot(normals, sample())), 1e-4f, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
    }

    TEST_METHOD(multiplyAddIsComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
    }

    TEST_METHOD(multiplyAddTakesEachLanesScale) {
      forEachLane(multiplyAdd(sample(), scales(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_4(scaleOf(lane)) + otherVector(lane);
      });
    }

    TEST_METHOD(mixInterpolatesComponentWise) {
      const auto factors = v_f32_4x8(v_f32_4(0.25f, 0.5f, 0.75f, 1.0f));
      forEachLane(mix(sample(), other(), factors), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * v_f32_4(0.25f, 0.5f, 0.75f, 1.0f);
      });
    }

    TEST_METHOD(mixInterpolatesByEachLanesFactor) {
      const auto factors = scales() * v_f32_8(0.25f);
      forEachLane(mix(sample(), other(), factors), 1e-4f, [](const ASizeT lane) {
        const auto factor = v_f32_4(scaleOf(lane) * 0.25f);
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * factor;
      });
    }
  };
}
