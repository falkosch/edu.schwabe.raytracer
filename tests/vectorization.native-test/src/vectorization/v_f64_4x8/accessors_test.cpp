#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x8_AccessorsTest) {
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

  public:
    TEST_METHOD(aosReadsTheVectorOfALane) {
      const auto given = sample();
      areEqual(sampleVector(0), aos<0>(given));
      areEqual(sampleVector(3), aos<3>(given));
      areEqual(sampleVector(7), aos<7>(given));
    }

    TEST_METHOD(aosWritesTheVectorOfALane) {
      auto given = sample();
      aos<5>(given, v_f64_4(100.0, 200.0, 300.0, 400.0));
      areEqual(v_f64_4(100.0, 200.0, 300.0, 400.0), aos<5>(given));
      areEqual(sampleVector(4), aos<4>(given));
      areEqual(sampleVector(6), aos<6>(given));
    }

    TEST_METHOD(soaReadsTheVectorOfAComponent) {
      const auto given = sample();
      Assert::IsTrue(allTrue(soa<VectorIndices::X>(given) == given.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Y>(given) == given.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Z>(given) == given.soaZ), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::W>(given) == given.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(soaWritesTheVectorOfAComponent) {
      auto given = sample();
      soa<VectorIndices::X>(given, v_f64_8(1.0));
      soa<VectorIndices::Y>(given, v_f64_8(2.0));
      soa<VectorIndices::Z>(given, v_f64_8(3.0));
      soa<VectorIndices::W>(given, v_f64_8(4.0));
      Assert::IsTrue(allTrue(given.soaX == v_f64_8(1.0)), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaY == v_f64_8(2.0)), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaZ == v_f64_8(3.0)), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaW == v_f64_8(4.0)), L"soaW", LINE_INFO());
    }
  };
}
