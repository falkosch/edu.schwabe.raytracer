#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(Blend256dTest) {
  public:
    TEST_METHOD(genericallyBlendsIdentities) {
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
        _mm256_store_pd(actual.data(), blend<false, false, false, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y), givenOnBitSet.at(VectorIndices::Z),
            givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, true, true, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(genericallyBlendsIndividuals) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, false, false, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, true, false, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, false, true, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, false, false, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(genericallyBlendsPairs) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, true, false, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, false, true, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, true, false, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, false, true, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(genericallyBlendsTriplets) {
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitNotSet{1.0, 2.0, 3.0, 4.0};
      const auto givenOnBitNotSetPack = _mm256_load_pd(givenOnBitNotSet.data());
      alignas(YMM_ALIGNMENT) constexpr std::array givenOnBitSet{5.0, 6.0, 7.0, 8.0};
      const auto givenOnBitSetPack = _mm256_load_pd(givenOnBitSet.data());
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};

      {
        constexpr std::array expected{
            givenOnBitNotSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<false, true, true, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitNotSet.at(VectorIndices::Y),
            givenOnBitSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, false, true, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y),
            givenOnBitNotSet.at(VectorIndices::Z), givenOnBitSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, true, false, true>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }

      {
        constexpr std::array expected{
            givenOnBitSet.at(VectorIndices::X), givenOnBitSet.at(VectorIndices::Y), givenOnBitSet.at(VectorIndices::Z),
            givenOnBitNotSet.at(VectorIndices::W)
        };
        _mm256_store_pd(actual.data(), blend<true, true, true, false>(givenOnBitNotSetPack, givenOnBitSetPack));
        Assert::AreEqual(expected, actual, L"blend value mismatch", LINE_INFO());
      }
    }
  };
#endif
}
