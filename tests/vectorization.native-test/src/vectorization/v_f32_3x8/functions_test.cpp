#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3x8_FunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2)
    static v_f32_3x8 sample() {
      return v_f32_3x8(
          v_f32_8(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f),
          v_f32_8(0.0f, -2.0f, -4.0f, -6.0f, -8.0f, -10.0f, -12.0f, -14.0f),
          v_f32_8(0.5f, -0.5f, -3.5f, -8.5f, -15.5f, -24.5f, -35.5f, -48.5f)
      );
    }

    static v_f32_3 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_32>(lane);
      return v_f32_3(1.0f + f, -2.0f * f, 0.5f - f * f);
    }

    static void areEqual(const v_f32_3 &expected, const v_f32_3 &actual, const Float_32 tolerance = 0.0f) {
      for (ASizeT i = 0; i < v_f32_3::SIZE; ++i) {
        Assert::AreEqual(expected[i], actual[i], tolerance, L"component mismatch", LINE_INFO());
      }
    }

    // Compares each lane's vector of actual with what single(lane) gives for the aos vectors
    template <typename Single>
    static void forEachLane(const v_f32_3x8 &actual, const Float_32 tolerance, Single single) {
      v_f32_3 stored[v_f32_3x8::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_3x8::SIZE_SOA; ++lane) {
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

    static v_f32_3x8 other() {
      return v_f32_3x8(
          v_f32_8(0.25f), v_f32_8(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f), v_f32_8(-1.0f)
      );
    }

    static v_f32_3 otherVector(const ASizeT lane) {
      return v_f32_3(0.25f, static_cast<Float_32>(lane), -1.0f);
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
      const auto single = v_f32_3(0.3f, -0.4f, 0.5f);
      forEachLane(dot(sample(), single), 1e-4f, [&](const ASizeT lane) { return dot(sampleVector(lane), single); });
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

    TEST_METHOD(crossIsEachLanesCrossProduct) {
      forEachLane(cross(sample(), other()), 1e-4f, [](const ASizeT lane) {
        return cross(sampleVector(lane), otherVector(lane));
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

    TEST_METHOD(refractEtaRefractsEachLanesVector) {
      // into the denser medium (eta 1 / 1.5): every lane refracts, as its single vector does
      const auto incident = normalize(sample());
      const auto normals = normalize(other());
      const auto single = [](const ASizeT lane) {
        return refractEta(normalize(sampleVector(lane)), normalize(otherVector(lane)), v_f32_3(1.0f / 1.5f));
      };
      forEachLane(refractEta(incident, normals, v_f32_8(1.0f / 1.5f)), 1e-5f, single);
      forEachLane(refractEta(incident, normals, dot(normals, incident), v_f32_8(1.0f / 1.5f)), 1e-5f, single);
    }

    TEST_METHOD(refractEtaTakesEachLanesEtaAndReflectsTotally) {
      // 60 degrees off the normal: out of glass (eta 1.5) the lanes reflect totally (zero vectors), the others refract
      const auto incident = v_f32_3x8(v_f32_3(std::sqrt(0.75f), -0.5f, 0.0f));
      const auto normal = v_f32_3x8(v_f32_3(0.0f, 1.0f, 0.0f));
      const auto etas = v_f32_8(1.0f, 1.5f, 1.0f / 1.5f, 1.5f, 1.1f, 2.4f, 1.0f / 2.4f, 1.0f);
      const auto refracted = refractEta(incident, normal, etas);
      v_f32_3 vectors[8];
      store(refracted, vectors);
      alignas(YMM_ALIGNMENT) Float_32 laneEtas[8];
      store(etas, laneEtas);
      for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
        const auto expected =
            refractEta(v_f32_3(std::sqrt(0.75f), -0.5f, 0.0f), v_f32_3(0.0f, 1.0f, 0.0f), v_f32_3(laneEtas[lane]));
        Assert::AreEqual(x(expected), x(vectors[lane]), 1e-6f, L"x", LINE_INFO());
        Assert::AreEqual(y(expected), y(vectors[lane]), 1e-6f, L"y", LINE_INFO());
        Assert::AreEqual(z(expected), z(vectors[lane]), 1e-6f, L"z", LINE_INFO());
        const auto total = laneEtas[lane] * std::sqrt(0.75f) > 1.0f;
        Assert::AreEqual(total, x(vectors[lane]) == 0.0f && y(vectors[lane]) == 0.0f, L"total reflection", LINE_INFO());
      }
      // unchanged direction without a change of the index
      Assert::AreEqual(std::sqrt(0.75f), x(vectors[0]), 1e-6f, L"eta 1, x", LINE_INFO());
      Assert::AreEqual(-0.5f, y(vectors[0]), 1e-6f, L"eta 1, y", LINE_INFO());
    }

    TEST_METHOD(multiplyAddIsComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
    }

    TEST_METHOD(multiplyAddTakesEachLanesScale) {
      forEachLane(multiplyAdd(sample(), scales(), other()), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_3(scaleOf(lane)) + otherVector(lane);
      });
    }

    TEST_METHOD(mixInterpolatesComponentWise) {
      const auto factors = v_f32_3x8(v_f32_3(0.25f, 0.5f, 0.75f));
      forEachLane(mix(sample(), other(), factors), 1e-4f, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * v_f32_3(0.25f, 0.5f, 0.75f);
      });
    }

    TEST_METHOD(mixInterpolatesByEachLanesFactor) {
      const auto factors = scales() * v_f32_8(0.25f);
      forEachLane(mix(sample(), other(), factors), 1e-4f, [](const ASizeT lane) {
        const auto factor = v_f32_3(scaleOf(lane) * 0.25f);
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * factor;
      });
    }
  };
}
