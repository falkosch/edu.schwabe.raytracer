#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_3_AccessorsTest) {
  public:
    static void assertComponents(
        const v_ui64_3::ValueType expectedX, const v_ui64_3::ValueType expectedY, const v_ui64_3::ValueType expectedZ,
        const v_ui64_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_ui64_3 withW(const UInt_64 x, const UInt_64 y, const UInt_64 z, const UInt_64 w) {
      return v_ui64_3(v_ui64_4(x, y, z, w).components);
    }

    TEST_METHOD(readsComponents) {
      const auto given = withW(1, 2, 3, 4);
      Assert::AreEqual(UInt_64{1}, component<VectorIndices::X>(given), L"component X", LINE_INFO());
      Assert::AreEqual(UInt_64{2}, component<VectorIndices::Y>(given), L"component Y", LINE_INFO());
      Assert::AreEqual(UInt_64{3}, component<VectorIndices::Z>(given), L"component Z", LINE_INFO());
      assertComponents(x(given), y(given), z(given), v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{3}), L"x, y, z");
      assertComponents(x1(given), x2(given), x3(given), v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{3}), L"x1, x2, x3");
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
      const auto replacement = v_ui64_3(UInt_64{7}, UInt_64{8}, UInt_64{9});
      assertComponents(7, 2, 3, replaceComponent(given, replacement, VectorIndices::X), L"vector X");
      assertComponents(1, 8, 3, replaceComponent(given, replacement, VectorIndices::Y), L"vector Y");
      assertComponents(1, 2, 9, replaceComponent(given, replacement, VectorIndices::Z), L"vector Z");
      assertComponents(6, 2, 3, replaceComponent(given, UInt_64{6}, VectorIndices::X), L"scalar X");
      assertComponents(1, 6, 3, replaceComponent(given, UInt_64{6}, VectorIndices::Y), L"scalar Y");
      assertComponents(1, 2, 6, replaceComponent(given, UInt_64{6}, VectorIndices::Z), L"scalar Z");
    }
  };
}
