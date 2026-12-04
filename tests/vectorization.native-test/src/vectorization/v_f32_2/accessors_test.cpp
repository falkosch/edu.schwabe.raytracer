#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_2_AccessorsTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    TEST_METHOD(readsComponents) {
      const auto given = withNaNAbove(1.0f, 2.0f);
      Assert::AreEqual(1.0f, component<VectorIndices::X>(given), L"component X", LINE_INFO());
      Assert::AreEqual(2.0f, component<VectorIndices::Y>(given), L"component Y", LINE_INFO());
      Assert::AreEqual(1.0f, x(given), L"x", LINE_INFO());
      Assert::AreEqual(2.0f, y(given), L"y", LINE_INFO());
      Assert::AreEqual(1.0f, x1(given), L"x1", LINE_INFO());
      Assert::AreEqual(2.0f, x2(given), L"x2", LINE_INFO());
    }

    TEST_METHOD(replacesComponents) {
      const auto given = withNaNAbove(1.0f, 2.0f);
      assertComponents(7.0f, 2.0f, replaceComponent<VectorIndices::X>(given, 7.0f), 0.0f, L"component X");
      assertComponents(1.0f, 7.0f, replaceComponent<VectorIndices::Y>(given, 7.0f), 0.0f, L"component Y");
      assertComponents(7.0f, 2.0f, replaceX(given, 7.0f), 0.0f, L"X");
      assertComponents(1.0f, 7.0f, replaceY(given, 7.0f), 0.0f, L"Y");
      assertComponents(7.0f, 2.0f, replaceX1(given, 7.0f), 0.0f, L"X1");
      assertComponents(1.0f, 7.0f, replaceX2(given, 7.0f), 0.0f, L"X2");
    }

    TEST_METHOD(replacesComponentsAtRuntimeIndices) {
      const auto given = withNaNAbove(1.0f, 2.0f);
      const v_f32_2 replacement{8.0f, 9.0f};
      assertComponents(8.0f, 2.0f, replaceComponent(given, replacement, VectorIndices::X), 0.0f, L"vector X");
      assertComponents(1.0f, 9.0f, replaceComponent(given, replacement, VectorIndices::Y), 0.0f, L"vector Y");
      assertComponents(6.0f, 2.0f, replaceComponent(given, 6.0f, VectorIndices::X), 0.0f, L"scalar X");
      assertComponents(1.0f, 6.0f, replaceComponent(given, 6.0f, VectorIndices::Y), 0.0f, L"scalar Y");
    }
  };
}
