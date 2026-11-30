#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_SelectsTest) {
  public:
    static v_f32_3 onTrue() {
      return v_f32_3(1.0f, 2.0f, 3.0f);
    }

    static v_f32_3 onFalse() {
      return v_f32_3(4.0f, 5.0f, 6.0f);
    }

    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(selectsByBool) {
      assertComponents(1.0f, 2.0f, 3.0f, select(true, onTrue(), onFalse()));
      assertComponents(4.0f, 5.0f, 6.0f, select(false, onTrue(), onFalse()));
    }

    TEST_METHOD(selectsByComparisonMask) {
      const v_f32_3::VectorBoolType mask = onTrue() < v_f32_3(2.5f);
      assertComponents(1.0f, 2.0f, 6.0f, select(mask, onTrue(), onFalse()));
    }

    TEST_METHOD(selectsByFloatMask) {
      assertComponents(4.0f, 2.0f, 6.0f, select(MaskY<v_f32_3>(), onTrue(), onFalse()));
      assertComponents(1.0f, 2.0f, 3.0f, select(MaskXYZ<v_f32_3>(), onTrue(), onFalse()));
      assertComponents(4.0f, 5.0f, 6.0f, select(MaskNone<v_f32_3>(), onTrue(), onFalse()));
    }
  };
}
