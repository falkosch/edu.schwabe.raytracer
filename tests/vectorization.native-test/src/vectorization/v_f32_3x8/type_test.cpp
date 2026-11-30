#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3x8_TypeTest) {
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

  public:
    TEST_METHOD(sizesAreComponentsTimesLanes) {
      Assert::AreEqual(ASizeT{8}, v_f32_3x8::SIZE_SOA, L"lanes", LINE_INFO());
      Assert::AreEqual(ASizeT{3}, v_f32_3x8::SIZE_AOS, L"components", LINE_INFO());
      Assert::AreEqual(ASizeT{24}, v_f32_3x8::SIZE, L"values", LINE_INFO());
    }

    TEST_METHOD(constructsFromSoaVectors) {
      const auto given = sample();
      Assert::IsTrue(allTrue(given.soaX == v_f32_8(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f)), L"soaX", LINE_INFO());
      Assert::AreEqual(-14.0f, x8(given.soaY), L"soaY", LINE_INFO());
      Assert::AreEqual(-48.5f, x8(given.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(constructsFromPackedVectors) {
      const auto given = sample();
      const auto actual = v_f32_3x8(given.soaX.components, given.soaY.components, given.soaZ.components);
      Assert::IsTrue(allTrue(actual.soaX == given.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == given.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == given.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(broadcastsAnAosVectorIntoEveryLane) {
      const auto actual = v_f32_3x8(v_f32_3(1.0f, 2.0f, 3.0f));
      Assert::IsTrue(allTrue(actual.soaX == v_f32_8(1.0f)), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f32_8(2.0f)), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f32_8(3.0f)), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(constructsFromAosVectorsLaneByLane) {
      v_f32_3 vectors[v_f32_3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < v_f32_3x8::SIZE_SOA; ++lane) {
        vectors[lane] = sampleVector(lane);
      }
      const auto actual = v_f32_3x8(vectors);
      const auto expected = sample();
      Assert::IsTrue(allTrue(actual.soaX == expected.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(aosVectorsFourthLanesDontMatter) {
      // NaN in the unspecified lane of every vector
      v_f32_3 vectors[v_f32_3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < v_f32_3x8::SIZE_SOA; ++lane) {
        const auto f = static_cast<Float_32>(lane);
        vectors[lane] = v_f32_3(v_f32_4(1.0f + f, -2.0f * f, 0.5f - f * f, std::numeric_limits<Float_32>::quiet_NaN()).components);
      }
      const auto actual = v_f32_3x8(vectors);
      const auto expected = sample();
      Assert::IsTrue(allTrue(actual.soaX == expected.soaX), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected.soaY), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(constructsFromValuesInSoaOrder) {
      alignas(YMM_ALIGNMENT) Float_32 values[v_f32_3x8::SIZE];
      for (ASizeT i = 0; i < v_f32_3x8::SIZE; ++i) {
        values[i] = static_cast<Float_32>(i);
      }
      const auto actual = v_f32_3x8(values);
      Assert::IsTrue(allTrue(actual.soaX == v_f32_8(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f)), L"soaX", LINE_INFO());
      Assert::AreEqual(8.0f, x1(actual.soaY), L"soaY", LINE_INFO());
      Assert::AreEqual(23.0f, x8(actual.soaZ), L"soaZ", LINE_INFO());
    }

    TEST_METHOD(storeGivesTheAosVectorsBack) {
      v_f32_3 stored[v_f32_3x8::SIZE_SOA];
      store(sample(), stored);
      for (ASizeT lane = 0; lane < v_f32_3x8::SIZE_SOA; ++lane) {
        areEqual(sampleVector(lane), stored[lane]);
      }
    }
  };
}
