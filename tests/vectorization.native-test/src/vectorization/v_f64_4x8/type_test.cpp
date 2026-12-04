#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x8_TypeTest) {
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
    TEST_METHOD(sizesAreComponentsTimesLanes) {
      Assert::AreEqual(ASizeT{8}, v_f64_4x8::SIZE_SOA, L"lanes", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, v_f64_4x8::SIZE_AOS, L"components", LINE_INFO());
      Assert::AreEqual(ASizeT{32}, v_f64_4x8::SIZE, L"values", LINE_INFO());
    }

    TEST_METHOD(constructsFromSoaVectors) {
      const auto given = sample();
      Assert::IsTrue(allTrue(given.soaX == v_f64_8(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0)), L"soaX", LINE_INFO());
      Assert::AreEqual(-14.0, x8(given.soaY), L"soaY", LINE_INFO());
      Assert::AreEqual(-48.5, x8(given.soaZ), L"soaZ", LINE_INFO());
      Assert::AreEqual(-1.5, x8(given.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(constructsFromPackedVectors) {
      const auto given = sample();
      const auto actual =
          v_f64_4x8(given.soaX.components, given.soaY.components, given.soaZ.components, given.soaW.components);
      Assert::IsTrue(allTrue(actual.soaX == given.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == given.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == given.soaZ), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == given.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(broadcastsAnAosVectorIntoEveryLane) {
      const auto actual = v_f64_4x8(v_f64_4(1.0, 2.0, 3.0, 4.0));
      Assert::IsTrue(allTrue(actual.soaX == v_f64_8(1.0)), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_8(2.0)), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_8(3.0)), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_8(4.0)), L"soaW", LINE_INFO());
    }

    TEST_METHOD(constructsFromAosVectorsLaneByLane) {
      v_f64_4 vectors[v_f64_4x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < v_f64_4x8::SIZE_SOA; ++lane) {
        vectors[lane] = sampleVector(lane);
      }
      const auto actual = v_f64_4x8(vectors);
      const auto expected = sample();
      Assert::IsTrue(allTrue(actual.soaX == expected.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected.soaZ), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == expected.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(constructsFromValuesInSoaOrder) {
      alignas(YMM_ALIGNMENT) Float_64 values[v_f64_4x8::SIZE];
      for (ASizeT i = 0; i < v_f64_4x8::SIZE; ++i) {
        values[i] = static_cast<Float_64>(i);
      }
      const auto actual = v_f64_4x8(values);
      Assert::IsTrue(allTrue(actual.soaX == v_f64_8(0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0)), L"soaX", LINE_INFO());
      Assert::AreEqual(8.0, x1(actual.soaY), L"soaY", LINE_INFO());
      Assert::AreEqual(23.0, x8(actual.soaZ), L"soaZ", LINE_INFO());
      Assert::AreEqual(31.0, x8(actual.soaW), L"soaW", LINE_INFO());
    }

    TEST_METHOD(storeGivesTheAosVectorsBack) {
      v_f64_4 stored[v_f64_4x8::SIZE_SOA];
      store(sample(), stored);
      for (ASizeT lane = 0; lane < v_f64_4x8::SIZE_SOA; ++lane) {
        areEqual(sampleVector(lane), stored[lane]);
      }
    }
  };
}
