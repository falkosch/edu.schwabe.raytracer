#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x8_FunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2, 2 - 0.5 i)
    static v_f64_4x8 sample() {
      return v_f64_4x8(
          v_f64_8(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0), v_f64_8(0.0, -2.0, -4.0, -6.0, -8.0, -10.0, -12.0, -14.0),
          v_f64_8(0.5, -0.5, -3.5, -8.5, -15.5, -24.5, -35.5, -48.5), v_f64_8(2.0, 1.5, 1.0, 0.5, 0.0, -0.5, -1.0, -1.5)
      );
    }

    static v_f64_4 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_64>(lane);
      return v_f64_4(1.0 + f, -2.0 * f, 0.5 - f * f, 2.0 - 0.5 * f);
    }

    static void areEqual(const v_f64_4 &expected, const v_f64_4 &actual, const Float_64 tolerance = 0.0) {
      for (ASizeT i = 0; i < v_f64_4::SIZE; ++i) {
        Assert::AreEqual(expected[i], actual[i], tolerance, L"component mismatch", LINE_INFO());
      }
    }

    // Compares each lane's vector of actual with what single(lane) gives for the aos vectors
    template <typename Single>
    static void forEachLane(const v_f64_4x8 &actual, const Float_64 tolerance, Single single) {
      v_f64_4 stored[v_f64_4x8::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f64_4x8::SIZE_SOA; ++lane) {
        areEqual(single(lane), stored[lane], tolerance);
      }
    }

    template <typename Single>
    static void forEachLane(const v_f64_8 &actual, const Float_64 tolerance, Single single) {
      alignas(YMM_ALIGNMENT) Float_64 stored[v_f64_8::SIZE];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f64_8::SIZE; ++lane) {
        Assert::AreEqual(single(lane), stored[lane], tolerance, L"lane mismatch", LINE_INFO());
      }
    }

    static v_f64_4x8 other() {
      return v_f64_4x8(v_f64_8(0.25), v_f64_8(0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0), v_f64_8(-1.0), v_f64_8(0.5));
    }

    static v_f64_4 otherVector(const ASizeT lane) {
      return v_f64_4(0.25, static_cast<Float_64>(lane), -1.0, 0.5);
    }

    static v_f64_8 scales() {
      return v_f64_8(0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0);
    }

    static Float_64 scaleOf(const ASizeT lane) {
      return 0.5 + 0.5 * static_cast<Float_64>(lane);
    }

  public:
    TEST_METHOD(dotIsEachLanesDotProduct) {
      forEachLane(dot(sample(), other()), 1e-4, [](const ASizeT lane) {
        return dot(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(dotWithOneVectorTakesItInEveryLane) {
      const auto single = v_f64_4(0.3, -0.4, 0.5, -0.6);
      forEachLane(dot(sample(), single), 1e-4, [&](const ASizeT lane) {
        return dot(sampleVector(lane), single);
      });
    }

    TEST_METHOD(lengthsAreEachLanesLengths) {
      forEachLane(length(sample()), 1e-4, [](const ASizeT lane) {
        return length(sampleVector(lane));
      });
      forEachLane(rlength(sample()), 1e-3, [](const ASizeT lane) {
        return 1.0 / length(sampleVector(lane));
      });
      forEachLane(distance(sample(), other()), 1e-4, [](const ASizeT lane) {
        return distance(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(normalizeScalesEachLaneToUnitLength) {
      const auto actual = normalize(sample());
      forEachLane(actual, 1e-6, [](const ASizeT lane) {
        return normalize(sampleVector(lane));
      });
      forEachLane(length(actual), 1e-6, [](const ASizeT) {
        return 1.0;
      });
    }

    TEST_METHOD(reflectMirrorsEachLanesVector) {
      const auto normals = normalize(other());
      forEachLane(reflect(sample(), normals), 1e-4, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
      forEachLane(reflect(sample(), normals, dot(normals, sample())), 1e-4, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
    }

    TEST_METHOD(multiplyAddIsComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
    }

    TEST_METHOD(multiplyAddTakesEachLanesScale) {
      forEachLane(multiplyAdd(sample(), scales(), other()), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) * v_f64_4(scaleOf(lane)) + otherVector(lane);
      });
    }

    TEST_METHOD(mixInterpolatesComponentWise) {
      const auto factors = v_f64_4x8(v_f64_4(0.25, 0.5, 0.75, 1.0));
      forEachLane(mix(sample(), other(), factors), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * v_f64_4(0.25, 0.5, 0.75, 1.0);
      });
    }

    TEST_METHOD(mixInterpolatesByEachLanesFactor) {
      const auto factors = scales() * v_f64_8(0.25);
      forEachLane(mix(sample(), other(), factors), 1e-4, [](const ASizeT lane) {
        const auto factor = v_f64_4(scaleOf(lane) * 0.25);
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * factor;
      });
    }
  };
}
