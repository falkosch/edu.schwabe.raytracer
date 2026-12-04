#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(SwizzledBlendMasked256dTest) {
  public:
    TEST_METHOD(variadicSwizzledBlendsIdentityOfTwoFloat4_64WithFloat4_64BitMask) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskNone<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskXYZW<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskXY<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicSwizzledBlendsTwoFloat4_64WithFloat4_64BitMask) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::W), givenOnBitNotSet.at(VectorIndices::Z),
            givenOnBitNotSet.at(VectorIndices::Y), givenOnBitNotSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::W, VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskNone<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::W), givenOnBitSet.at(VectorIndices::Z),
            givenOnBitSet.at(VectorIndices::Y), givenOnBitSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::W, VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskXYZW<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::W), givenOnBitNotSet.at(VectorIndices::Z),
            givenOnBitNotSet.at(VectorIndices::Y), givenOnBitNotSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::W, VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskX<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::X),
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, MaskXY<PackedFloat4_256>()
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicSwizzledBlendsTwoFloat4_64WithBool4_64BitMask) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(
                givenOnBitNotSetPack, givenOnBitSetPack, _mm256_castpd_si256(MaskNone<PackedFloat4_256>())
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(
                givenOnBitNotSetPack, givenOnBitSetPack, _mm256_castpd_si256(MaskXYZW<PackedFloat4_256>())
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::W), givenOnBitSet.at(VectorIndices::Z),
            givenOnBitNotSet.at(VectorIndices::Y), givenOnBitNotSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::W, VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, _mm256_castpd_si256(MaskXY<PackedFloat4_256>())
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::W), givenOnBitSet.at(VectorIndices::Z),
            givenOnBitSet.at(VectorIndices::Y), givenOnBitNotSet.at(VectorIndices::X)
        };
        _mm256_store_pd(
            actual.data(),
            swizzledBlendMasked<VectorIndices::W, VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(
                givenOnBitNotSetPack, givenOnBitSetPack, _mm256_castpd_si256(MaskYZ<PackedFloat4_256>())
            )
        );
        Assert::AreEqual(expected, actual, L"swizzled blend masked value mismatch", LINE_INFO());
      }
    }
  };
#endif
}
