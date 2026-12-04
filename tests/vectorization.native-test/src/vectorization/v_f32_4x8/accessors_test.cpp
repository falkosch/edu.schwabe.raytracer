#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_4x8_AccessorsTest) {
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

  public:
    TEST_METHOD(aosReadsTheVectorOfALane) {
      const auto given = sample();
      areEqual(sampleVector(0), aos<0>(given));
      areEqual(sampleVector(3), aos<3>(given));
      areEqual(sampleVector(7), aos<7>(given));
    }

    TEST_METHOD(aosWritesTheVectorOfALane) {
      auto given = sample();
      aos<5>(given, v_f32_4(100.0f, 200.0f, 300.0f, 400.0f));
      areEqual(v_f32_4(100.0f, 200.0f, 300.0f, 400.0f), aos<5>(given));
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
      soa<VectorIndices::X>(given, v_f32_8(1.0f));
      soa<VectorIndices::Y>(given, v_f32_8(2.0f));
      soa<VectorIndices::Z>(given, v_f32_8(3.0f));
      soa<VectorIndices::W>(given, v_f32_8(4.0f));
      Assert::IsTrue(allTrue(given.soaX == v_f32_8(1.0f)), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaY == v_f32_8(2.0f)), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaZ == v_f32_8(3.0f)), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(given.soaW == v_f32_8(4.0f)), L"soaW", LINE_INFO());
    }
  };
}
