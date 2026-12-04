#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3x8_FunctionsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2)
    static v_f64_3x8 sample() {
      return v_f64_3x8(
          v_f64_8(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0), v_f64_8(0.0, -2.0, -4.0, -6.0, -8.0, -10.0, -12.0, -14.0),
          v_f64_8(0.5, -0.5, -3.5, -8.5, -15.5, -24.5, -35.5, -48.5)
      );
    }

    static v_f64_3 sampleVector(const ASizeT lane) {
      const auto f = static_cast<Float_64>(lane);
      return v_f64_3(1.0 + f, -2.0 * f, 0.5 - f * f);
    }

    static void areEqual(const v_f64_3 &expected, const v_f64_3 &actual, const Float_64 tolerance = 0.0) {
      for (ASizeT i = 0; i < v_f64_3::SIZE; ++i) {
        Assert::AreEqual(expected[i], actual[i], tolerance, L"component mismatch", LINE_INFO());
      }
    }

    // Compares each lane's vector of actual with what single(lane) gives for the aos vectors
    template <typename Single>
    static void forEachLane(const v_f64_3x8 &actual, const Float_64 tolerance, Single single) {
      v_f64_3 stored[v_f64_3x8::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f64_3x8::SIZE_SOA; ++lane) {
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

    static v_f64_3x8 other() {
      return v_f64_3x8(v_f64_8(0.25), v_f64_8(0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0), v_f64_8(-1.0));
    }

    static v_f64_3 otherVector(const ASizeT lane) {
      return v_f64_3(0.25, static_cast<Float_64>(lane), -1.0);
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
      const auto single = v_f64_3(0.3, -0.4, 0.5);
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

    TEST_METHOD(crossIsEachLanesCrossProduct) {
      forEachLane(cross(sample(), other()), 1e-4, [](const ASizeT lane) {
        return cross(sampleVector(lane), otherVector(lane));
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

    TEST_METHOD(refractEtaRefractsEachLanesVector) {
      // into the denser medium (eta 1 / 1.5): every lane refracts, as its single vector does
      const auto incident = normalize(sample());
      const auto normals = normalize(other());
      const auto single = [](const ASizeT lane) {
        return refractEta(normalize(sampleVector(lane)), normalize(otherVector(lane)), v_f64_3(1.0 / 1.5));
      };
      forEachLane(refractEta(incident, normals, v_f64_8(1.0 / 1.5)), 1e-5, single);
      forEachLane(refractEta(incident, normals, dot(normals, incident), v_f64_8(1.0 / 1.5)), 1e-5, single);
    }

    TEST_METHOD(refractEtaTakesEachLanesEtaAndReflectsTotally) {
      // 60 degrees off the normal: out of glass (eta 1.5) the lanes reflect totally (zero vectors), the others refract
      const auto incident = v_f64_3x8(v_f64_3(std::sqrt(0.75), -0.5, 0.0));
      const auto normal = v_f64_3x8(v_f64_3(0.0, 1.0, 0.0));
      const auto etas = v_f64_8(1.0, 1.5, 1.0 / 1.5, 1.5, 1.1, 2.4, 1.0 / 2.4, 1.0);
      const auto refracted = refractEta(incident, normal, etas);
      v_f64_3 vectors[8];
      store(refracted, vectors);
      alignas(YMM_ALIGNMENT) Float_64 laneEtas[8];
      store(etas, laneEtas);
      for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
        const auto expected =
            refractEta(v_f64_3(std::sqrt(0.75), -0.5, 0.0), v_f64_3(0.0, 1.0, 0.0), v_f64_3(laneEtas[lane]));
        Assert::AreEqual(x(expected), x(vectors[lane]), 1e-6, L"x", LINE_INFO());
        Assert::AreEqual(y(expected), y(vectors[lane]), 1e-6, L"y", LINE_INFO());
        Assert::AreEqual(z(expected), z(vectors[lane]), 1e-6, L"z", LINE_INFO());
        const auto total = laneEtas[lane] * std::sqrt(0.75) > 1.0;
        Assert::AreEqual(total, x(vectors[lane]) == 0.0 && y(vectors[lane]) == 0.0, L"total reflection", LINE_INFO());
      }
      // unchanged direction without a change of the index
      Assert::AreEqual(std::sqrt(0.75), x(vectors[0]), 1e-6, L"eta 1, x", LINE_INFO());
      Assert::AreEqual(-0.5, y(vectors[0]), 1e-6, L"eta 1, y", LINE_INFO());
    }

    TEST_METHOD(multiplyAddIsComponentWise) {
      forEachLane(multiplyAdd(sample(), other(), other()), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane) + otherVector(lane);
      });
    }

    TEST_METHOD(multiplyAddTakesEachLanesScale) {
      forEachLane(multiplyAdd(sample(), scales(), other()), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) * v_f64_3(scaleOf(lane)) + otherVector(lane);
      });
    }

    TEST_METHOD(mixInterpolatesComponentWise) {
      const auto factors = v_f64_3x8(v_f64_3(0.25, 0.5, 0.75));
      forEachLane(mix(sample(), other(), factors), 1e-4, [](const ASizeT lane) {
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * v_f64_3(0.25, 0.5, 0.75);
      });
    }

    TEST_METHOD(mixInterpolatesByEachLanesFactor) {
      const auto factors = scales() * v_f64_8(0.25);
      forEachLane(mix(sample(), other(), factors), 1e-4, [](const ASizeT lane) {
        const auto factor = v_f64_3(scaleOf(lane) * 0.25);
        return sampleVector(lane) + (otherVector(lane) - sampleVector(lane)) * factor;
      });
    }
  };
}
