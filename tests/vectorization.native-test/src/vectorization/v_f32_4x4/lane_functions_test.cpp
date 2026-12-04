#include "vectorization_tests.h"

namespace vectorization::test {
  // The functions and conversions that take each lane's aos vector as one vector, as v_f32_3x8's do
  TEST_CLASS(v_f32_4x4_LaneFunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2, 2)
    static v_f32_4x4 sample() {
      return v_f32_4x4(
          v_f32_4(1.0f, 2.0f, 3.0f, 4.0f), v_f32_4(0.0f, -2.0f, -4.0f, -6.0f), v_f32_4(0.5f, -0.5f, -3.5f, -8.5f),
          v_f32_4(2.0f)
      );
    }

    static v_f32_4 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_32>(lane);
      return v_f32_4(1.0f + f, -2.0f * f, 0.5f - f * f, 2.0f);
    }

    static v_f32_4x4 other() {
      return v_f32_4x4(v_f32_4(0.25f), v_f32_4(0.0f, 1.0f, 2.0f, 3.0f), v_f32_4(-1.0f), v_f32_4(0.5f));
    }

    static v_f32_4 otherVector(const ASizeT lane) {
      return v_f32_4(0.25f, static_cast<Float_32>(lane), -1.0f, 0.5f);
    }

    template <typename Single>
    static void forEachLane(const v_f32_4x4 &actual, const Float_32 tolerance, Single single) {
      v_f32_4 stored[v_f32_4x4::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_4x4::SIZE_SOA; ++lane) {
        const auto expected = single(lane);
        for (ASizeT i = 0; i < v_f32_4::SIZE; ++i) {
          Assert::AreEqual(expected[i], stored[lane][i], tolerance, L"component mismatch", LINE_INFO());
        }
      }
    }

    template <typename Single>
    static void forEachLane(const v_f32_4 &actual, const Float_32 tolerance, Single single) {
      for (ASizeT lane = 0; lane < v_f32_4::SIZE; ++lane) {
        Assert::AreEqual(single(lane), actual[lane], tolerance, L"lane mismatch", LINE_INFO());
      }
    }

    static v_f32_4 scales() {
      return v_f32_4(0.5f, 1.0f, 1.5f, 2.0f);
    }

    static Float_32 scaleOf(const ASizeT lane) {
      return 0.5f + 0.5f * static_cast<Float_32>(lane);
    }

  public:
    TEST_METHOD(constructsFromAosVectorsLaneByLane) {
      v_f32_4 vectors[v_f32_4x4::SIZE_SOA];
      for (ASizeT lane = 0; lane < v_f32_4x4::SIZE_SOA; ++lane) {
        vectors[lane] = sampleVector(lane);
      }
      const auto actual = v_f32_4x4(vectors);
      const auto expected = sample();
      Assert::IsTrue(allTrue(actual.soaX == expected.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected.soaZ), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == expected.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(storeGivesTheAosVectorsBack) {
      forEachLane(sample(), 0.0f, [](const ASizeT lane) { return sampleVector(lane); });
    }

    TEST_METHOD(negates) {
      forEachLane(-sample(), 0.0f, [](const ASizeT lane) { return -sampleVector(lane); });
    }

    TEST_METHOD(dotIsEachLanesDotProduct) {
      forEachLane(dot(sample(), other()), 1e-4f, [](const ASizeT lane) {
        return dot(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(lengthsAreEachLanesLengths) {
      forEachLane(length(sample()), 1e-4f, [](const ASizeT lane) { return length(sampleVector(lane)); });
      forEachLane(rlength(sample()), 1e-3f, [](const ASizeT lane) { return 1.0f / length(sampleVector(lane)); });
      forEachLane(distance(sample(), other()), 1e-4f, [](const ASizeT lane) {
        return distance(sampleVector(lane), otherVector(lane));
      });
    }

    TEST_METHOD(normalizeScalesEachLaneToUnitLength) {
      const auto actual = normalize(sample());
      forEachLane(actual, 1e-6f, [](const ASizeT lane) { return normalize(sampleVector(lane)); });
      forEachLane(length(actual), 1e-6f, [](const ASizeT) { return 1.0f; });
    }

    TEST_METHOD(reflectMirrorsEachLanesVector) {
      forEachLane(reflect(sample(), normalize(other())), 1e-4f, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
    }

    TEST_METHOD(multiplyAddAndMixAreComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
      forEachLane(mix(sample(), other(), v_f32_4x4(v_f32_4(0.25f, 0.25f, 0.25f, 0.25f))), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * 0.25f;
      });
    }

    TEST_METHOD(dotWithOneVectorTakesItInEveryLane) {
      const auto single = v_f32_4(0.3f, -0.4f, 0.5f, -0.6f);
      forEachLane(dot(sample(), single), 1e-4f, [&](const ASizeT lane) {
        return dot(sampleVector(lane), single);
      });
    }

    TEST_METHOD(reflectTakesEachLanesCosine) {
      const auto normals = normalize(other());
      forEachLane(reflect(sample(), normals, dot(normals, sample())), 1e-4f, [](const ASizeT lane) {
        return reflect(sampleVector(lane), normalize(otherVector(lane)));
      });
    }

    TEST_METHOD(scalesEachLanesVectorByItsScale) {
      // a v_f32_4 is a scale per lane here, not an aos vector
      forEachLane(sample() * scales(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_4(scaleOf(lane));
      });
      forEachLane(scales() * sample(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_4(scaleOf(lane));
      });
      forEachLane(sample() / scales(), 1e-5f, [](const ASizeT lane) {
        return sampleVector(lane) / v_f32_4(scaleOf(lane));
      });
      auto scaled = sample();
      scaled *= scales();
      forEachLane(scaled, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_4(scaleOf(lane));
      });
      auto divided = sample();
      divided /= scales();
      forEachLane(divided, 1e-5f, [](const ASizeT lane) {
        return sampleVector(lane) / v_f32_4(scaleOf(lane));
      });
    }

    TEST_METHOD(multiplyAddAndMixTakeEachLanesScale) {
      forEachLane(multiplyAdd(sample(), scales(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_4(scaleOf(lane)) + otherVector(lane);
      });
      forEachLane(mix(sample(), other(), scales() * v_f32_4(0.25f)), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * v_f32_4(scaleOf(lane) * 0.25f);
      });
    }

    TEST_METHOD(multipliesEachLanesRowVectorWithAMatrix) {
      const auto matrix = m_f32_4x4(
          v_f32_4(0.0f, 0.0f, 1.0f, 0.0f), v_f32_4(2.0f, 0.0f, 0.0f, 0.0f), v_f32_4(0.0f, 3.0f, 0.0f, 0.0f),
          v_f32_4(0.0f, 0.0f, 0.0f, 4.0f)
      );
      forEachLane(sample() * matrix, 0.0f, [](const ASizeT lane) {
        const auto v = sampleVector(lane);
        return v_f32_4(2.0f * v[1], 3.0f * v[2], v[0], 4.0f * v[3]);
      });
    }

    TEST_METHOD(compoundAssignmentsReturnTheirTarget) {
      auto sum = sample();
      (sum += other()) += other();
      forEachLane(sum, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) + otherVector(lane) + otherVector(lane);
      });
    }
  };
}
