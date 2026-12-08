#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(GatherTest) {
  public:
    // a table whose element i is 10 i + 0.5, read by indices out of order, repeated and at both ends
    static constexpr ASizeT TableSize = 12;

    TEST_METHOD(gathersPackedFloat4_128) {
      alignas(YMM_ALIGNMENT) std::array<Float_32, TableSize> table{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0f * static_cast<Float_32>(i) + 0.5f;
      }
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> actual{};
      _mm_store_ps(actual.data(), gather(table.data(), _mm_setr_epi32(11, 0, 7, 7)));
      Assert::AreEqual(110.5f, actual[0], L"x lane", LINE_INFO());
      Assert::AreEqual(0.5f, actual[1], L"y lane", LINE_INFO());
      Assert::AreEqual(70.5f, actual[2], L"z lane", LINE_INFO());
      Assert::AreEqual(70.5f, actual[3], L"w lane", LINE_INFO());
    }

    TEST_METHOD(gathersPackedFloat2_128) {
      alignas(YMM_ALIGNMENT) std::array<Float_64, TableSize> table{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0 * static_cast<Float_64>(i) + 0.5;
      }
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::X2> actual{};
      _mm_store_pd(actual.data(), gather(table.data(), _mm_set_epi64x(0, 11)));
      Assert::AreEqual(110.5, actual[0], L"x lane", LINE_INFO());
      Assert::AreEqual(0.5, actual[1], L"y lane", LINE_INFO());
    }

    // indices before the pointer: they are signed
    TEST_METHOD(gathersByNegativeIndices) {
      alignas(YMM_ALIGNMENT) std::array<Float_32, TableSize> table{};
      alignas(YMM_ALIGNMENT) std::array<Float_64, TableSize> doubles{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0f * static_cast<Float_32>(i) + 0.5f;
        doubles[i] = 10.0 * static_cast<Float_64>(i) + 0.5;
      }
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> actual{};
      _mm_store_ps(actual.data(), gather(table.data() + 4, _mm_setr_epi32(-4, -1, 0, 7)));
      Assert::AreEqual(0.5f, actual[0], L"x lane", LINE_INFO());
      Assert::AreEqual(30.5f, actual[1], L"y lane", LINE_INFO());
      Assert::AreEqual(40.5f, actual[2], L"z lane", LINE_INFO());
      Assert::AreEqual(110.5f, actual[3], L"w lane", LINE_INFO());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::X2> actualDoubles{};
      _mm_store_pd(actualDoubles.data(), gather(doubles.data() + 4, _mm_set_epi64x(-1, -4)));
      Assert::AreEqual(0.5, actualDoubles[0], L"x lane, doubles", LINE_INFO());
      Assert::AreEqual(30.5, actualDoubles[1], L"y lane, doubles", LINE_INFO());
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(gathersPackedFloat8_256) {
      alignas(YMM_ALIGNMENT) std::array<Float_32, TableSize> table{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0f * static_cast<Float_32>(i) + 0.5f;
      }
      const std::array<Int_32, VectorSizes::X8> indices{11, 0, 7, 7, 3, 10, 1, 5};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> actual{};
      _mm256_store_ps(actual.data(), gather(table.data(), _mm256_setr_epi32(11, 0, 7, 7, 3, 10, 1, 5)));
      for (ASizeT lane = 0; lane < VectorSizes::X8; ++lane) {
        Assert::AreEqual(table[static_cast<ASizeT>(indices[lane])], actual[lane], L"lane", LINE_INFO());
      }
    }

    TEST_METHOD(gathersPackedFloat4_256) {
      alignas(YMM_ALIGNMENT) std::array<Float_64, TableSize> table{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0 * static_cast<Float_64>(i) + 0.5;
      }
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};
      _mm256_store_pd(actual.data(), gather(table.data(), _mm256_setr_epi64x(11, 0, 7, 7)));
      Assert::AreEqual(110.5, actual[0], L"x lane", LINE_INFO());
      Assert::AreEqual(0.5, actual[1], L"y lane", LINE_INFO());
      Assert::AreEqual(70.5, actual[2], L"z lane", LINE_INFO());
      Assert::AreEqual(70.5, actual[3], L"w lane", LINE_INFO());
    }

    // indices before the pointer in the 256-bit gathers
    TEST_METHOD(gathersByNegativeIndices256) {
      alignas(YMM_ALIGNMENT) std::array<Float_32, TableSize> table{};
      alignas(YMM_ALIGNMENT) std::array<Float_64, TableSize> doubles{};
      for (ASizeT i = 0; i < TableSize; ++i) {
        table[i] = 10.0f * static_cast<Float_32>(i) + 0.5f;
        doubles[i] = 10.0 * static_cast<Float_64>(i) + 0.5;
      }
      const std::array<Int_32, VectorSizes::X8> indices{-4, -1, 0, 7, -3, 2, -2, 6};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> actual{};
      _mm256_store_ps(actual.data(), gather(table.data() + 4, _mm256_setr_epi32(-4, -1, 0, 7, -3, 2, -2, 6)));
      for (ASizeT lane = 0; lane < VectorSizes::X8; ++lane) {
        Assert::AreEqual(table[static_cast<ASizeT>(indices[lane] + 4)], actual[lane], L"lane", LINE_INFO());
      }
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actualDoubles{};
      _mm256_store_pd(actualDoubles.data(), gather(doubles.data() + 4, _mm256_setr_epi64x(-4, -1, 0, 7)));
      Assert::AreEqual(0.5, actualDoubles[0], L"x lane, doubles", LINE_INFO());
      Assert::AreEqual(30.5, actualDoubles[1], L"y lane, doubles", LINE_INFO());
      Assert::AreEqual(40.5, actualDoubles[2], L"z lane, doubles", LINE_INFO());
      Assert::AreEqual(110.5, actualDoubles[3], L"w lane, doubles", LINE_INFO());
    }
#endif
  };
}
