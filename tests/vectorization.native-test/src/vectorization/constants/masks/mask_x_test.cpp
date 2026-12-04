#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(MaskXTest) {
  public:
    TEST_METHOD(returnsPackedFloat2_128Mask) {
      const auto actual = MaskX<PackedFloat2_128>();
      Assert::AreEqual(ASizeT{128}, bitCount(swizzle<VectorIndices::X, VectorIndices::X>(actual)));
      Assert::AreEqual(ASizeT{0}, bitCount(swizzle<VectorIndices::Y, VectorIndices::Y>(actual)));
    }

    TEST_METHOD(returnsPackedFloat4_128Mask) {
      const auto actual = MaskX<PackedFloat4_128>();
      Assert::AreEqual(
          ASizeT{128}, bitCount(swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(actual))
      );
      Assert::AreEqual(
          ASizeT{0}, bitCount(swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual))
      );
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(returnsPackedFloat8_256Mask) {
      const auto actual = MaskX<PackedFloat8_256>();
      Assert::AreEqual(
          ASizeT{256}, bitCount(swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(actual))
      );
      Assert::AreEqual(
          ASizeT{0}, bitCount(swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual))
      );
    }

    TEST_METHOD(returnsPackedFloat4_256Mask) {
      const auto actual = MaskX<PackedFloat4_256>();
      Assert::AreEqual(
          ASizeT{256}, bitCount(swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(actual))
      );
      Assert::AreEqual(
          ASizeT{0}, bitCount(swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual))
      );
    }
#endif
  };
}
