#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3x8_OperatorsTest) {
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
    TEST_METHOD(negates) {
      forEachLane(-sample(), 0.0, [](const ASizeT lane) {
        return -sampleVector(lane);
      });
    }

    TEST_METHOD(addsSubtractsMultipliesAndDividesComponentWise) {
      const auto divisor = other() + v_f64_3x8(v_f64_3(1.0, 1.0, 3.0));
      forEachLane(sample() + other(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane) + otherVector(lane);
      });
      forEachLane(sample() - other(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane) - otherVector(lane);
      });
      forEachLane(sample() * other(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane);
      });
      forEachLane(sample() / divisor, 1e-5, [](const ASizeT lane) {
        return sampleVector(lane) / (otherVector(lane) + v_f64_3(1.0, 1.0, 3.0));
      });
    }

    TEST_METHOD(scalesEachLanesVectorByItsScale) {
      forEachLane(sample() * scales(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane) * v_f64_3(scaleOf(lane));
      });
      forEachLane(scales() * sample(), 0.0, [](const ASizeT lane) {
        return sampleVector(lane) * v_f64_3(scaleOf(lane));
      });
      forEachLane(sample() / scales(), 1e-5, [](const ASizeT lane) {
        return sampleVector(lane) / v_f64_3(scaleOf(lane));
      });
    }

    TEST_METHOD(multipliesEachLanesRowVectorWithAMatrix) {
      // the rows' fourth components and the fourth row don't show
      const auto matrix = m_f64_4x4(
          v_f64_4(0.0, 0.0, 1.0, 9.0), v_f64_4(2.0, 0.0, 0.0, 9.0), v_f64_4(0.0, 3.0, 0.0, 9.0),
          v_f64_4(7.0, 7.0, 7.0, 7.0)
      );
      forEachLane(sample() * matrix, 0.0, [](const ASizeT lane) {
        const auto v = sampleVector(lane);
        return v_f64_3(2.0 * v[1], 3.0 * v[2], v[0]);
      });
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      auto sum = sample();
      sum += other();
      forEachLane(sum, 0.0, [](const ASizeT lane) {
        return sampleVector(lane) + otherVector(lane);
      });
      auto difference = sample();
      difference -= other();
      forEachLane(difference, 0.0, [](const ASizeT lane) {
        return sampleVector(lane) - otherVector(lane);
      });
      auto product = sample();
      product *= other();
      forEachLane(product, 0.0, [](const ASizeT lane) {
        return sampleVector(lane) * otherVector(lane);
      });
      auto quotient = sample();
      quotient /= v_f64_3x8(v_f64_3(2.0, 4.0, 8.0));
      forEachLane(quotient, 0.0, [](const ASizeT lane) {
        return sampleVector(lane) / v_f64_3(2.0, 4.0, 8.0);
      });
      auto scaled = sample();
      scaled *= scales();
      forEachLane(scaled, 0.0, [](const ASizeT lane) {
        return sampleVector(lane) * v_f64_3(scaleOf(lane));
      });
      auto divided = sample();
      divided /= scales();
      forEachLane(divided, 1e-5, [](const ASizeT lane) {
        return sampleVector(lane) / v_f64_3(scaleOf(lane));
      });
    }

    TEST_METHOD(comparesEachLanesVectorsAsAWhole) {
      // lanes 1 and 2 differ in one component each, lane 3 by a NaN
      const auto given = v_f64_3x8(v_f64_3(1.0, 2.0, 3.0));
      auto changed = given;
      aos<1>(changed, v_f64_3(1.5, 2.0, 3.0));
      aos<2>(changed, v_f64_3(1.0, 2.0, 3.5));
      aos<3>(changed, opaque(v_f64_3(1.0, 2.0, std::numeric_limits<Float_64>::quiet_NaN())));
      Assert::AreEqual(Int_32{0xf1}, static_cast<Int_32>(isNegative(given == changed)), L"==", LINE_INFO());
      Assert::AreEqual(Int_32{0xE}, static_cast<Int_32>(isNegative(given != changed)), L"!=", LINE_INFO());
      Assert::AreEqual(Int_32{0xff}, static_cast<Int_32>(isNegative(given == given)), L"== itself", LINE_INFO());
      Assert::AreEqual(Int_32{0xf7}, static_cast<Int_32>(isNegative(changed == changed)), L"NaN", LINE_INFO());
    }
  };
}
