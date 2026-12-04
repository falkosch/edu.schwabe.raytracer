#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3x4_OperatorsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5f - i^2)
    static v_f32_3x4 sample() {
      return v_f32_3x4(
          v_f32_4(1.0f, 2.0f, 3.0f, 4.0f), v_f32_4(0.0f, -2.0f, -4.0f, -6.0f), v_f32_4(0.5f, -0.5f, -3.5f, -8.5f)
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
    static void forEachLane(const v_f32_3x4 &actual, const Float_32 tolerance, Single single) {
      v_f32_3 stored[v_f32_3x4::SIZE_SOA];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_3x4::SIZE_SOA; ++lane) {
        areEqual(single(lane), stored[lane], tolerance);
      }
    }

    template <typename Single>
    static void forEachLane(const v_f32_4 &actual, const Float_32 tolerance, Single single) {
      alignas(YMM_ALIGNMENT) Float_32 stored[v_f32_4::SIZE];
      store(actual, stored);
      for (ASizeT lane = 0; lane < v_f32_4::SIZE; ++lane) {
        Assert::AreEqual(single(lane), stored[lane], tolerance, L"lane mismatch", LINE_INFO());
      }
    }

    static v_f32_3x4 other() {
      return v_f32_3x4(v_f32_4(0.25f), v_f32_4(0.0f, 1.0f, 2.0f, 3.0f), v_f32_4(-1.0f));
    }

    static v_f32_3 otherVector(const ASizeT lane) {
      return v_f32_3(0.25f, static_cast<Float_32>(lane), -1.0f);
    }

    static v_f32_4 scales() {
      return v_f32_4(0.5f, 1.0f, 1.5f, 2.0f);
    }

    static Float_32 scaleOf(const ASizeT lane) {
      return 0.5f + 0.5f * static_cast<Float_32>(lane);
    }

  public:
    TEST_METHOD(negates) {
      forEachLane(-sample(), 0.0f, [](const ASizeT lane) {
        return -sampleVector(lane);
      });
    }

    TEST_METHOD(addsSubtractsMultipliesAndDividesComponentWise) {
      const auto divisor = other() + v_f32_3x4(v_f32_3(1.0f, 1.0f, 3.0f));
      forEachLane(sample() + other(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) + otherVector(lane);
      });
      forEachLane(sample() - other(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) - otherVector(lane);
      });
      forEachLane(sample() * other(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane);
      });
      forEachLane(sample() / divisor, 1e-5f, [](const ASizeT lane) {
        return sampleVector(lane) / (otherVector(lane) + v_f32_3(1.0f, 1.0f, 3.0f));
      });
    }

    TEST_METHOD(scalesEachLanesVectorByItsScale) {
      forEachLane(sample() * scales(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_3(scaleOf(lane));
      });
      forEachLane(scales() * sample(), 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_3(scaleOf(lane));
      });
      forEachLane(sample() / scales(), 1e-5f, [](const ASizeT lane) {
        return sampleVector(lane) / v_f32_3(scaleOf(lane));
      });
    }

    TEST_METHOD(multipliesEachLanesRowVectorWithAMatrix) {
      // the rows' fourth components and the fourth row don't show
      const auto matrix = m_f32_4x4(
          v_f32_4(0.0f, 0.0f, 1.0f, 9.0f), v_f32_4(2.0f, 0.0f, 0.0f, 9.0f), v_f32_4(0.0f, 3.0f, 0.0f, 9.0f),
          v_f32_4(7.0f, 7.0f, 7.0f, 7.0f)
      );
      forEachLane(sample() * matrix, 0.0f, [](const ASizeT lane) {
        const auto v = sampleVector(lane);
        return v_f32_3(2.0f * v[1], 3.0f * v[2], v[0]);
      });
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      auto sum = sample();
      sum += other();
      forEachLane(sum, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) + otherVector(lane);
      });
      auto difference = sample();
      difference -= other();
      forEachLane(difference, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) - otherVector(lane);
      });
      auto product = sample();
      product *= other();
      forEachLane(product, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane);
      });
      auto quotient = sample();
      quotient /= v_f32_3x4(v_f32_3(2.0f, 4.0f, 8.0f));
      forEachLane(quotient, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) / v_f32_3(2.0f, 4.0f, 8.0f);
      });
      auto scaled = sample();
      scaled *= scales();
      forEachLane(scaled, 0.0f, [](const ASizeT lane) {
        return sampleVector(lane) * v_f32_3(scaleOf(lane));
      });
      auto divided = sample();
      divided /= scales();
      forEachLane(divided, 1e-5f, [](const ASizeT lane) {
        return sampleVector(lane) / v_f32_3(scaleOf(lane));
      });
    }

    TEST_METHOD(comparesEachLanesVectorsAsAWhole) {
      // lanes 1 and 2 differ in one component each, lane 3 by a NaN
      const auto given = v_f32_3x4(v_f32_3(1.0f, 2.0f, 3.0f));
      auto changed = given;
      aos<1>(changed, v_f32_3(1.5f, 2.0f, 3.0f));
      aos<2>(changed, v_f32_3(1.0f, 2.0f, 3.5f));
      aos<3>(changed, opaque(v_f32_3(1.0f, 2.0f, std::numeric_limits<Float_32>::quiet_NaN())));
      Assert::AreEqual(Int_32{0x1}, static_cast<Int_32>(isNegative(given == changed)), L"==", LINE_INFO());
      Assert::AreEqual(Int_32{0xE}, static_cast<Int_32>(isNegative(given != changed)), L"!=", LINE_INFO());
      Assert::AreEqual(Int_32{0xf}, static_cast<Int_32>(isNegative(given == given)), L"== itself", LINE_INFO());
      Assert::AreEqual(Int_32{0x7}, static_cast<Int_32>(isNegative(changed == changed)), L"NaN", LINE_INFO());
    }
  };
}
