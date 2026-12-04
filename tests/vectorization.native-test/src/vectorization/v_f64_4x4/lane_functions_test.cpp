#include "vectorization_tests.h"

namespace vectorization::test {
  // The functions and conversions that take each lane's aos vector as one vector, as v_f64_3x8's do
  TEST_CLASS(v_f64_4x4_LaneFunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2, 2)
    static v_f64_4x4 sample() {
      return v_f64_4x4(
          v_f64_4(1.0, 2.0, 3.0, 4.0), v_f64_4(0.0, -2.0, -4.0, -6.0), v_f64_4(0.5, -0.5, -3.5, -8.5), v_f64_4(2.0)
      );
    }

    static v_f64_4 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_64>(lane);
      return v_f64_4(1.0 + f, -2.0 * f, 0.5 - f * f, 2.0);
    }

    static v_f64_4x4 other() {
      return v_f64_4x4(v_f64_4(0.25), v_f64_4(0.0, 1.0, 2.0, 3.0), v_f64_4(-1.0), v_f64_4(0.5));
    }

    static v_f64_4 otherVector(const ASizeT lane) {
      return v_f64_4(0.25, static_cast<Float_64>(lane), -1.0, 0.5);
    }

    template <typename Single>
    static void forEachLane(const v_f64_4x4 &actual, const Float_64 tolerance, Single single) {
      v_f64_4 stored[v_f64_4x4::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f64_4x4::SIZE_SOA; ++lane) {
        const auto expected = single(lane);
        for (ASizeT i = 0; i < v_f64_4::SIZE; ++i) {
          Assert::AreEqual(expected[i], stored[lane][i], tolerance, L"component mismatch", LINE_INFO());
        }
      }
    }

    template <typename Single>
    static void forEachLane(const v_f64_4 &actual, const Float_64 tolerance, Single single) {
      for (ASizeT lane = 0; lane < v_f64_4::SIZE; ++lane) {
        Assert::AreEqual(single(lane), actual[lane], tolerance, L"lane mismatch", LINE_INFO());
      }
    }

  public:
    TEST_METHOD(constructsFromAosVectorsLaneByLane) {
      v_f64_4 vectors[v_f64_4x4::SIZE_SOA];
      for (ASizeT lane = 0; lane < v_f64_4x4::SIZE_SOA; ++lane) {
        vectors[lane] = sampleVector(lane);
      }
      const auto actual = v_f64_4x4(vectors);
      const auto expected = sample();
      Assert::IsTrue(allTrue(actual.soaX == expected.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected.soaZ), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == expected.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(storeGivesTheAosVectorsBack) {
      forEachLane(sample(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane);
      });
    }

    TEST_METHOD(negates) {
      forEachLane(-sample(), 0.0, [](const ASizeT lane) {
        return -sampleVector(lane);
      });
    }

    TEST_METHOD(dotIsEachLanesDotProduct) {
      forEachLane(dot(sample(), other()), 1e-4, [](const ASizeT lane) {
        return dot(sampleVector(lane), otherVector(lane));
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
      forEachLane(reflect(sample(), normalize(other())), 1e-4, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
    }

    TEST_METHOD(multiplyAddAndMixAreComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
      forEachLane(mix(sample(), other(), v_f64_4x4(v_f64_4(0.25, 0.25, 0.25, 0.25))), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * 0.25;
      });
    }
  };
}
