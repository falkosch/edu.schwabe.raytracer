#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_2_AccessorsTest) {
  public:
    static void assertComponents(
        const v_i32_2::ValueType expectedX, const v_i32_2::ValueType expectedY, const v_i32_2 &actual,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
    }

    // x and y with the given upper lanes
    static v_i32_2 withZW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_2(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(readsComponents) {
      const auto given = withZW(1, 2, 3, 4);
      Assert::AreEqual(Int_32{1}, component<VectorIndices::X>(given), L"component X", LINE_INFO());
      Assert::AreEqual(Int_32{2}, component<VectorIndices::Y>(given), L"component Y", LINE_INFO());
      assertComponents(x(given), y(given), v_i32_2(Int_32{1}, Int_32{2}), L"x, y");
      assertComponents(x1(given), x2(given), v_i32_2(Int_32{1}, Int_32{2}), L"x1, x2");
    }

    TEST_METHOD(replacesComponents) {
      const auto given = withZW(1, 2, 3, 4);
      assertComponents(7, 2, replaceComponent<VectorIndices::X>(given, 7), L"component X");
      assertComponents(1, 7, replaceComponent<VectorIndices::Y>(given, 7), L"component Y");
      assertComponents(7, 2, replaceX(given, 7), L"X");
      assertComponents(1, 7, replaceY(given, 7), L"Y");
      assertComponents(7, 2, replaceX1(given, 7), L"X1");
      assertComponents(1, 7, replaceX2(given, 7), L"X2");
      assertComponents(8, 2, replaceComponent(given, v_i32_2(Int_32{8}, Int_32{9}), VectorIndices::X), L"vector X");
      assertComponents(1, 9, replaceComponent(given, v_i32_2(Int_32{8}, Int_32{9}), VectorIndices::Y), L"vector Y");
      assertComponents(6, 2, replaceComponent(given, Int_32{6}, VectorIndices::X), L"scalar X");
      assertComponents(1, 6, replaceComponent(given, Int_32{6}, VectorIndices::Y), L"scalar Y");
    }
  };
}
