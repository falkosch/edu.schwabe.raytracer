#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(CompilerIntrinsicsTest) {
  public:
    TEST_METHOD(hasFixedSizeTypes) {
      Assert::AreEqual(
          ASizeT{8}, sizeof(Int_8) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{8}, sizeof(UInt_8) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{16}, sizeof(Int_16) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{16}, sizeof(UInt_16) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{32}, sizeof(Int_32) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{32}, sizeof(UInt_32) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{64}, sizeof(Int_64) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{64}, sizeof(UInt_64) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );

      Assert::AreEqual(
          ASizeT{32}, sizeof(Float_32) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{64}, sizeof(Float_64) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size", LINE_INFO()
      );

      Assert::AreEqual(
          ASizeT{128}, sizeof(PackedInts_128) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{128}, sizeof(PackedFloat4_128) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{128}, sizeof(PackedFloat2_128) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );

      Assert::AreEqual(
          ASizeT{256}, sizeof(PackedInts_256) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{256}, sizeof(PackedFloat8_256) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{256}, sizeof(PackedFloat4_256) * ASizeT{std::numeric_limits<UInt_8>::digits}, L"wrong fixed size",
          LINE_INFO()
      );
    }

    TEST_METHOD(hasSignedTypes) {
      Assert::IsTrue(std::is_signed_v<Int_8>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Int_16>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Int_32>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Int_64>, L"type should be signed", LINE_INFO());

      Assert::IsTrue(std::is_signed_v<Float_32>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Float_64>, L"type should be signed", LINE_INFO());

      Assert::IsTrue(std::is_signed_v<Bool_8>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Bool_16>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Bool_32>, L"type should be signed", LINE_INFO());
      Assert::IsTrue(std::is_signed_v<Bool_64>, L"type should be signed", LINE_INFO());
    }

    TEST_METHOD(hasUnsignedTypes) {
      Assert::IsFalse(std::is_signed_v<ASizeT>, L"type shouldn't be signed", LINE_INFO());

      Assert::IsFalse(std::is_signed_v<UInt_8>, L"type shouldn't be signed", LINE_INFO());
      Assert::IsFalse(std::is_signed_v<UInt_16>, L"type shouldn't be signed", LINE_INFO());
      Assert::IsFalse(std::is_signed_v<UInt_32>, L"type shouldn't be signed", LINE_INFO());
      Assert::IsFalse(std::is_signed_v<UInt_64>, L"type shouldn't be signed", LINE_INFO());
    }

    TEST_METHOD(generatesMasksForInt4_32) {
      Assert::AreEqual(
          0 + 0 + 0 + 0 + 0 + 0 + 0 + 0, BLEND_MASK_INT4_32(0, 0, 0, 0), L"  0 != MASK(0,0,0,0)", LINE_INFO()
      );

      Assert::AreEqual(
          1 + 2 + 0 + 0 + 16 + 32 + 0 + 0, BLEND_MASK_INT4_32(1, 0, 1, 0), L" 51 != MASK(1,0,1,0)", LINE_INFO()
      );

      Assert::AreEqual(
          0 + 0 + 4 + 8 + 0 + 0 + 64 + 128, BLEND_MASK_INT4_32(0, 1, 0, 1), L"204 != MASK(0,1,0,1)", LINE_INFO()
      );

      Assert::AreEqual(
          1 + 2 + 4 + 8 + 16 + 32 + 64 + 128, BLEND_MASK_INT4_32(1, 1, 1, 1), L"255 != MASK(1,1,1,1)", LINE_INFO()
      );
    }

    TEST_METHOD(convertsPackedUInt_32ToFloat32) {
      alignas(YMM_ALIGNMENT) constexpr std::array<UInt_32, VectorSizes::W> given{0, 1, 2, 3};
      const auto givenPacked = _mm_load_si128(given.data());
      constexpr std::array expected{0.0f, 1.0f, 2.0f, 3.0f};

      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> actual{};
      _mm_store_ps(actual.data(), vectorization::_mm_cvtepu32_ps(givenPacked));

      Assert::AreEqual(expected, actual, L"conversion mismatch", LINE_INFO());
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(convertsPackedUInt_32ToFloat32WithOneRounding) {
      forEachSample<v_ui32_4>([](const v_ui32_4 &v) {
        const v_f32_4 actual(vectorization::_mm_cvtepu32_ps(v.components));
        for (auto lane = Zero<ASizeT>(); lane < v_ui32_4::SIZE; ++lane) {
          Assert::AreEqual(static_cast<Float_32>(v[lane]), actual[lane], L"sample", LINE_INFO());
        }
      });
      // just above the middle of two floats: rounded to 31 bits first, it falls onto the middle and then to the lower
      const v_f32_4 actual(vectorization::_mm_cvtepu32_ps(v_ui32_4(UInt_32{0x81000081}).components));
      Assert::AreEqual(static_cast<Float_32>(UInt_32{0x81000081}), x(actual), L"0x81000081", LINE_INFO());
    }

    TEST_METHOD(convertsPacked8UInt_32ToFloat32LikeTheHalves) {
      // the high bit set (0x80000000 and above) as well as small and 24-bit values, in lane order
      alignas(YMM_ALIGNMENT) constexpr std::array<UInt_32, VectorSizes::X8> given{
          0u, 1u, 0x00ffffffu, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xc13fa9a9u, 0xffffffffu
      };
      const auto givenPacked = _mm256_load_si256(reinterpret_cast<const PackedInts_256 *>(given.data()));

      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> actual{};
      _mm256_store_ps(actual.data(), vectorization::_mm256_cvtepu32_ps(givenPacked));

      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> halves{};
      _mm_store_ps(halves.data(), vectorization::_mm_cvtepu32_ps(_mm_load_si128(given.data())));
      _mm_store_ps(halves.data() + 4, vectorization::_mm_cvtepu32_ps(_mm_load_si128(given.data() + 4)));

      Assert::AreEqual(halves, actual, L"each lane as the 128-bit conversion", LINE_INFO());
      Assert::AreEqual(0.0f, actual[0], L"0", LINE_INFO());
      Assert::AreEqual(1.0f, actual[1], L"1", LINE_INFO());
      Assert::AreEqual(16777215.0f, actual[2], L"2^24 - 1 exactly", LINE_INFO());
      Assert::AreEqual(2147483648.0f, actual[4], L"2^31", LINE_INFO());
      Assert::AreEqual(4294967296.0f, actual[7], L"2^32 - 1 rounds to 2^32", LINE_INFO());
    }

    TEST_METHOD(joinsHalvesInOrder) {
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> doubles{};
      _mm256_store_pd(doubles.data(), joinHalves(_mm_setr_pd(1, 2), _mm_setr_pd(3, 4)));
      Assert::AreEqual(std::array<Float_64, VectorSizes::W>{1, 2, 3, 4}, doubles, L"doubles", LINE_INFO());

      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> floats{};
      _mm256_store_ps(floats.data(), joinHalves(_mm_setr_ps(1, 2, 3, 4), _mm_setr_ps(5, 6, 7, 8)));
      Assert::AreEqual(std::array<Float_32, VectorSizes::X8>{1, 2, 3, 4, 5, 6, 7, 8}, floats, L"floats", LINE_INFO());

      alignas(YMM_ALIGNMENT) std::array<Int_32, VectorSizes::X8> ints{};
      _mm256_store_si256(
          reinterpret_cast<PackedInts_256 *>(ints.data()),
          joinHalves(_mm_setr_epi32(1, 2, 3, 4), _mm_setr_epi32(5, 6, 7, 8))
      );
      Assert::IsTrue(std::array<Int_32, VectorSizes::X8>{1, 2, 3, 4, 5, 6, 7, 8} == ints, L"integers", LINE_INFO());
    }
#endif
  };
}
