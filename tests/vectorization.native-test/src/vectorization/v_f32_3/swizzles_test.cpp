#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_SwizzlesTest) {
  public:
    // NaN in the fourth lane: no swizzle may bring it into a component
    static v_f32_3 given() {
      return v_f32_3(_mm_set_ps(NotANumber<Float_32>(), 3.0f, 2.0f, 1.0f));
    }

    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(genericSwizzleKeepsTheOrder) {
      assertComponents(
          1.0f, 2.0f, 3.0f, swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z>(given())
      );
    }

    TEST_METHOD(genericSwizzleReverses) {
      assertComponents(
          3.0f, 2.0f, 1.0f, swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(given())
      );
    }

    TEST_METHOD(genericSwizzleRotates) {
      assertComponents(
          2.0f, 3.0f, 1.0f, swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(given())
      );
    }

    TEST_METHOD(swizzlesXXX) {
      assertComponents(1.0f, 1.0f, 1.0f, xxx(given()));
    }

    TEST_METHOD(swizzlesXXY) {
      assertComponents(1.0f, 1.0f, 2.0f, xxy(given()));
    }

    TEST_METHOD(swizzlesXXZ) {
      assertComponents(1.0f, 1.0f, 3.0f, xxz(given()));
    }

    TEST_METHOD(swizzlesXYX) {
      assertComponents(1.0f, 2.0f, 1.0f, xyx(given()));
    }

    TEST_METHOD(swizzlesXYY) {
      assertComponents(1.0f, 2.0f, 2.0f, xyy(given()));
    }

    TEST_METHOD(swizzlesXZX) {
      assertComponents(1.0f, 3.0f, 1.0f, xzx(given()));
    }

    TEST_METHOD(swizzlesXZY) {
      assertComponents(1.0f, 3.0f, 2.0f, xzy(given()));
    }

    TEST_METHOD(swizzlesXZZ) {
      assertComponents(1.0f, 3.0f, 3.0f, xzz(given()));
    }

    TEST_METHOD(swizzlesYXX) {
      assertComponents(2.0f, 1.0f, 1.0f, yxx(given()));
    }

    TEST_METHOD(swizzlesYXY) {
      assertComponents(2.0f, 1.0f, 2.0f, yxy(given()));
    }

    TEST_METHOD(swizzlesYXZ) {
      assertComponents(2.0f, 1.0f, 3.0f, yxz(given()));
    }

    TEST_METHOD(swizzlesYYX) {
      assertComponents(2.0f, 2.0f, 1.0f, yyx(given()));
    }

    TEST_METHOD(swizzlesYYY) {
      assertComponents(2.0f, 2.0f, 2.0f, yyy(given()));
    }

    TEST_METHOD(swizzlesYYZ) {
      assertComponents(2.0f, 2.0f, 3.0f, yyz(given()));
    }

    TEST_METHOD(swizzlesYZX) {
      assertComponents(2.0f, 3.0f, 1.0f, yzx(given()));
    }

    TEST_METHOD(swizzlesYZY) {
      assertComponents(2.0f, 3.0f, 2.0f, yzy(given()));
    }

    TEST_METHOD(swizzlesYZZ) {
      assertComponents(2.0f, 3.0f, 3.0f, yzz(given()));
    }

    TEST_METHOD(swizzlesZXX) {
      assertComponents(3.0f, 1.0f, 1.0f, zxx(given()));
    }

    TEST_METHOD(swizzlesZXY) {
      assertComponents(3.0f, 1.0f, 2.0f, zxy(given()));
    }

    TEST_METHOD(swizzlesZXZ) {
      assertComponents(3.0f, 1.0f, 3.0f, zxz(given()));
    }

    TEST_METHOD(swizzlesZYX) {
      assertComponents(3.0f, 2.0f, 1.0f, zyx(given()));
    }

    TEST_METHOD(swizzlesZYY) {
      assertComponents(3.0f, 2.0f, 2.0f, zyy(given()));
    }

    TEST_METHOD(swizzlesZYZ) {
      assertComponents(3.0f, 2.0f, 3.0f, zyz(given()));
    }

    TEST_METHOD(swizzlesZZX) {
      assertComponents(3.0f, 3.0f, 1.0f, zzx(given()));
    }

    TEST_METHOD(swizzlesZZY) {
      assertComponents(3.0f, 3.0f, 2.0f, zzy(given()));
    }

    TEST_METHOD(swizzlesZZZ) {
      assertComponents(3.0f, 3.0f, 3.0f, zzz(given()));
    }
  };
}
