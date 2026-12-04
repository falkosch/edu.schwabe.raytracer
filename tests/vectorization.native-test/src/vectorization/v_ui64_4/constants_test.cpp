#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_4_ConstantsTest) {
  public:
    TEST_METHOD(hasZero) {
      const auto actual = Zero<v_ui64_4>();
      Assert::AreEqual(UInt_64{0}, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{0}, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{0}, z(actual), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{0}, w(actual), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(hasOne) {
      const auto actual = One<v_ui64_4>();
      Assert::AreEqual(UInt_64{1}, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{1}, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{1}, z(actual), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{1}, w(actual), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(zeroIsAllZero) {
      const auto z = Zero<v_ui64_4>();
      Assert::AreEqual(UInt_64{0}, x(z), L"X", LINE_INFO());
      Assert::AreEqual(UInt_64{0}, w(z), L"W", LINE_INFO());
    }

    TEST_METHOD(hasMaskAll) {
      Assert::AreEqual(ASizeT{256}, laneBitCount(MaskAll<v_ui64_4>()));
    }

    TEST_METHOD(hasMaskX) {
      const auto actual = MaskX<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{0},
          laneBitCount(
              swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskXY) {
      const auto actual = MaskXY<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{0},
          laneBitCount(
              swizzle<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskXYZ) {
      const auto actual = MaskXYZ<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::Z>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{0},
          laneBitCount(
              swizzle<VectorIndices::W, VectorIndices::W, VectorIndices::W, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskXYZW) {
      Assert::AreEqual(ASizeT{256}, laneBitCount(MaskXYZW<v_ui64_4>()));
    }

    TEST_METHOD(hasMaskY) {
      const auto actual = MaskY<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::Y, VectorIndices::Y>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
      Assert::AreEqual(
          ASizeT{0},
          laneBitCount(
              swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskYZ) {
      const auto actual = MaskYZ<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::Y, VectorIndices::Z>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskYZW) {
      const auto actual = MaskYZW<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskZ) {
      const auto actual = MaskZ<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::Z, VectorIndices::Z>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskZW) {
      const auto actual = MaskZW<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasMaskW) {
      const auto actual = MaskW<v_ui64_4>();
      Assert::AreEqual(
          ASizeT{256},
          laneBitCount(
              swizzle<VectorIndices::W, VectorIndices::W, VectorIndices::W, VectorIndices::W>(actual)
          ),
          L"wrong mask constant value", LINE_INFO()
      );
    }

    TEST_METHOD(hasTwo) {
      const auto actual = Two<v_ui64_4>();
      Assert::AreEqual(UInt_64{2}, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{2}, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{2}, z(actual), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(UInt_64{2}, w(actual), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(hasOneW) {
      const v_ui64_4 expected{0u, 0u, 0u, 1u};
      Assert::IsTrue(allTrue(expected == OneW<v_ui64_4>()));
    }

    TEST_METHOD(oneXYZWHaveOneInTheirComponent) {
      assertLanes(
          [](const ASizeT i) {
            return i == 0 ? 1 : 0;
          },
          OneX<v_ui64_4>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? 1 : 0;
          },
          OneY<v_ui64_4>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 2 ? 1 : 0;
          },
          OneZ<v_ui64_4>(), L"OneZ", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 3 ? 1 : 0;
          },
          OneW<v_ui64_4>(), L"OneW", LINE_INFO()
      );
    }
  };
}
