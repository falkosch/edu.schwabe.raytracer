#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(BlendMasked128iTest) {
    // a lane's highest bit alone decides, with all others set or not
    template <typename V>
    static void assertGoesByTheHighestBit(const wchar_t *const name) {
      using T = typename V::ValueType;
      constexpr auto Bits = static_cast<int>(8 * sizeof(T));
      const auto highest = static_cast<T>(UInt_64{1} << (Bits - 1));
      const auto others = static_cast<T>(~(UInt_64{1} << (Bits - 1)));
      const auto a = lanesOf<V>([](const ASizeT i) {
        return static_cast<Int_64>(0x1112131415161718 + i);
      });
      const auto b = lanesOf<V>([](const ASizeT i) {
        return static_cast<Int_64>(0x6162636465666768 + i);
      });
      const auto mask = lanesOf<V>([&](const ASizeT i) {
        return i % 2 == 0 ? highest : others;
      });
      assertLanes(
          [&](const ASizeT i) {
            return i % 2 == 0 ? b[i] : a[i];
          },
          blendMasked(a, b, mask), name, LINE_INFO()
      );
    }

  public:
    TEST_METHOD(blendsTheLanesOfEveryIntegerTypeByTheirHighestBit) {
      assertGoesByTheHighestBit<v_i8_16>(L"v_i8_16");
      assertGoesByTheHighestBit<v_ui8_16>(L"v_ui8_16");
      assertGoesByTheHighestBit<v_i8_32>(L"v_i8_32");
      assertGoesByTheHighestBit<v_ui8_32>(L"v_ui8_32");
      assertGoesByTheHighestBit<v_i16_8>(L"v_i16_8");
      assertGoesByTheHighestBit<v_ui16_8>(L"v_ui16_8");
      assertGoesByTheHighestBit<v_i16_16>(L"v_i16_16");
      assertGoesByTheHighestBit<v_ui16_16>(L"v_ui16_16");
      assertGoesByTheHighestBit<v_i32_4>(L"v_i32_4");
      assertGoesByTheHighestBit<v_ui32_4>(L"v_ui32_4");
      assertGoesByTheHighestBit<v_i32_8>(L"v_i32_8");
      assertGoesByTheHighestBit<v_ui32_8>(L"v_ui32_8");
      assertGoesByTheHighestBit<v_i64_2>(L"v_i64_2");
      assertGoesByTheHighestBit<v_ui64_2>(L"v_ui64_2");
      assertGoesByTheHighestBit<v_i64_4>(L"v_i64_4");
      assertGoesByTheHighestBit<v_ui64_4>(L"v_ui64_4");
    }

    TEST_METHOD(variadicBlendsTwoBool4_32WithBool4_32BitMask) {
      auto givenOnBitNotSet = _mm_set1_epi32(1);
      auto givenOnBitSet = _mm_set1_epi32(2);

      {
        auto expected = _mm_setr_epi32(1, 1, 1, 1);
        auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, _mm_castps_si128(MaskNone<PackedFloat4_128>()));
        auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }

      {
        auto expected = _mm_setr_epi32(2, 1, 1, 1);
        auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, _mm_castps_si128(MaskX<PackedFloat4_128>()));
        auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }

      {
        auto expected = _mm_setr_epi32(2, 2, 1, 1);
        auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, _mm_castps_si128(MaskXY<PackedFloat4_128>()));
        auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }

      {
        auto expected = _mm_setr_epi32(2, 2, 2, 1);
        auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, _mm_castps_si128(MaskXYZ<PackedFloat4_128>()));
        auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }

      {
        auto expected = _mm_setr_epi32(2, 2, 2, 2);
        auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, _mm_castps_si128(MaskXYZW<PackedFloat4_128>()));
        auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }
    }

    TEST_METHOD(variadicBlendsTwoBool_128WithBool_128BitMask) {
      const auto givenOnBitNotSet = MaskNone<PackedInts_128>();
      const auto givenOnBitSet = MaskAll<PackedInts_128>();

      {
        const auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<PackedInts_128>());
        const auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }

      {
        const auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<PackedInts_128>());
        const auto matchExpected = _mm_cmpeq_epi32(expected, actual);
        Assert::AreEqual(
            1, _mm_testc_si128(matchExpected, MaskAll<PackedInts_128>()), L"blend masked value mismatch", LINE_INFO()
        );
      }
    }
  };
}
