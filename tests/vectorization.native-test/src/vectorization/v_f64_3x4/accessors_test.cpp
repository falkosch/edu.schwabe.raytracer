#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3x4_AccessorsTest) {
    // lane i holds the vector (1 + i, -2 i, 0.5 - i^2)
    static v_f64_3x4 sample() {
      return v_f64_3x4(v_f64_4(1.0, 2.0, 3.0, 4.0), v_f64_4(0.0, -2.0, -4.0, -6.0), v_f64_4(0.5, -0.5, -3.5, -8.5));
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

  public:
    TEST_METHOD(aosReadsTheVectorOfALane) {
      const auto given = sample();
      areEqual(sampleVector(0), aos<0>(given));
      areEqual(sampleVector(2), aos<2>(given));
      areEqual(sampleVector(3), aos<3>(given));
    }

    TEST_METHOD(aosReadsTheVectorOfALaneByAnIndexAtRunTime) {
      const auto given = sample();
      for (ASizeT lane = 0; lane < v_f64_3x4::SIZE_SOA; ++lane) {
        areEqual(sampleVector(lane), aos(given, lane));
      }
    }

    TEST_METHOD(aosWritesTheVectorOfALane) {
      auto given = sample();
      aos<2>(given, v_f64_3(100.0, 200.0, 300.0));
      areEqual(v_f64_3(100.0, 200.0, 300.0), aos<2>(given));
      areEqual(sampleVector(1), aos<1>(given));
      areEqual(sampleVector(3), aos<3>(given));
    }

    TEST_METHOD(soaReadsTheVectorOfAComponent) {
      const auto given = sample();
      Assert::IsTrue(allTrue(soa<VectorIndices::X>(given) == given.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Y>(given) == given.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Z>(given) == given.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(soaWritesTheVectorOfAComponent) {
      auto given = sample();
      soa<VectorIndices::X>(given, v_f64_4(1.0));
      soa<VectorIndices::Y>(given, v_f64_4(2.0));
      soa<VectorIndices::Z>(given, v_f64_4(3.0));
      Assert::IsTrue(allTrue(given.soaX == v_f64_4(1.0)), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaY == v_f64_4(2.0)), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaZ == v_f64_4(3.0)), L"soaZ", LINE_INFO());
    }
  };
}
