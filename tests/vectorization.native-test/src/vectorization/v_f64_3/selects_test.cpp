#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_SelectsTest) {
  public:
    static v_f64_3 onTrue() {
      return v_f64_3(1.0, 2.0, 3.0);
    }

    static v_f64_3 onFalse() {
      return v_f64_3(4.0, 5.0, 6.0);
    }

    static void assertComponents(
        const v_f64_3::ValueType expectedX, const v_f64_3::ValueType expectedY, const v_f64_3::ValueType expectedZ,
        const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(selectsByBool) {
      assertComponents(1.0, 2.0, 3.0, select(true, onTrue(), onFalse()));
      assertComponents(4.0, 5.0, 6.0, select(false, onTrue(), onFalse()));
    }

    TEST_METHOD(selectsByComparisonMask) {
      const v_f64_3::VectorBoolType mask = onTrue() < v_f64_3(2.5);
      assertComponents(1.0, 2.0, 6.0, select(mask, onTrue(), onFalse()));
    }

    TEST_METHOD(selectsByFloatMask) {
      assertComponents(4.0, 2.0, 6.0, select(MaskY<v_f64_3>(), onTrue(), onFalse()));
      assertComponents(1.0, 2.0, 3.0, select(MaskXYZ<v_f64_3>(), onTrue(), onFalse()));
      assertComponents(4.0, 5.0, 6.0, select(MaskNone<v_f64_3>(), onTrue(), onFalse()));
    }
  };
}
