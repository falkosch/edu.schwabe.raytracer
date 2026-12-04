#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_3_AccessorsTest) {
  public:
    static void assertComponents(
        const v_i32_3::ValueType expectedX, const v_i32_3::ValueType expectedY, const v_i32_3::ValueType expectedZ,
        const v_i32_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_i32_3 withW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_3(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(readsComponents) {
      const auto given = withW(1, 2, 3, 4);
      Assert::AreEqual(Int_32{1}, component<VectorIndices::X>(given), L"component X", LINE_INFO());
      Assert::AreEqual(Int_32{2}, component<VectorIndices::Y>(given), L"component Y", LINE_INFO());
      Assert::AreEqual(Int_32{3}, component<VectorIndices::Z>(given), L"component Z", LINE_INFO());
      assertComponents(x(given), y(given), z(given), v_i32_3(Int_32{1}, Int_32{2}, Int_32{3}), L"x, y, z");
      assertComponents(x1(given), x2(given), x3(given), v_i32_3(Int_32{1}, Int_32{2}, Int_32{3}), L"x1, x2, x3");
    }

    TEST_METHOD(replacesComponents) {
      const auto given = withW(1, 2, 3, 4);
      assertComponents(7, 2, 3, replaceComponent<VectorIndices::X>(given, 7), L"component X");
      assertComponents(1, 7, 3, replaceComponent<VectorIndices::Y>(given, 7), L"component Y");
      assertComponents(1, 2, 7, replaceComponent<VectorIndices::Z>(given, 7), L"component Z");
      assertComponents(7, 2, 3, replaceX(given, 7), L"X");
      assertComponents(1, 7, 3, replaceY(given, 7), L"Y");
      assertComponents(1, 2, 7, replaceZ(given, 7), L"Z");
      assertComponents(7, 2, 3, replaceX1(given, 7), L"X1");
      assertComponents(1, 7, 3, replaceX2(given, 7), L"X2");
      assertComponents(1, 2, 7, replaceX3(given, 7), L"X3");
    }

    TEST_METHOD(replacesComponentsAtRuntimeIndices) {
      const auto given = withW(1, 2, 3, 4);
      const auto replacement = v_i32_3(Int_32{7}, Int_32{8}, Int_32{9});
      assertComponents(7, 2, 3, replaceComponent(given, replacement, VectorIndices::X), L"vector X");
      assertComponents(1, 8, 3, replaceComponent(given, replacement, VectorIndices::Y), L"vector Y");
      assertComponents(1, 2, 9, replaceComponent(given, replacement, VectorIndices::Z), L"vector Z");
      assertComponents(6, 2, 3, replaceComponent(given, Int_32{6}, VectorIndices::X), L"scalar X");
      assertComponents(1, 6, 3, replaceComponent(given, Int_32{6}, VectorIndices::Y), L"scalar Y");
      assertComponents(1, 2, 6, replaceComponent(given, Int_32{6}, VectorIndices::Z), L"scalar Z");
    }
  };
}
