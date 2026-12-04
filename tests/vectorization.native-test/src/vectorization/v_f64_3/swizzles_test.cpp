#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_SwizzlesTest) {
  public:
    // NaN in the fourth lane: no swizzle may bring it into a component
    static v_f64_3 given() {
      return v_f64_3(v_f64_4(1.0, 2.0, 3.0, NotANumber<Float_64>()).components);
    }

    static void assertComponents(
        const v_f64_3::ValueType expectedX, const v_f64_3::ValueType expectedY, const v_f64_3::ValueType expectedZ,
        const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(genericSwizzleKeepsTheOrder) {
      assertComponents(1.0, 2.0, 3.0, swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z>(given()));
    }

    TEST_METHOD(genericSwizzleReverses) {
      assertComponents(3.0, 2.0, 1.0, swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(given()));
    }

    TEST_METHOD(genericSwizzleRotates) {
      assertComponents(2.0, 3.0, 1.0, swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(given()));
    }

    TEST_METHOD(swizzlesXXX) { assertComponents(1.0, 1.0, 1.0, xxx(given())); }

    TEST_METHOD(swizzlesXXY) { assertComponents(1.0, 1.0, 2.0, xxy(given())); }

    TEST_METHOD(swizzlesXXZ) { assertComponents(1.0, 1.0, 3.0, xxz(given())); }

    TEST_METHOD(swizzlesXYX) { assertComponents(1.0, 2.0, 1.0, xyx(given())); }

    TEST_METHOD(swizzlesXYY) { assertComponents(1.0, 2.0, 2.0, xyy(given())); }

    TEST_METHOD(swizzlesXZX) { assertComponents(1.0, 3.0, 1.0, xzx(given())); }

    TEST_METHOD(swizzlesXZY) { assertComponents(1.0, 3.0, 2.0, xzy(given())); }

    TEST_METHOD(swizzlesXZZ) { assertComponents(1.0, 3.0, 3.0, xzz(given())); }

    TEST_METHOD(swizzlesYXX) { assertComponents(2.0, 1.0, 1.0, yxx(given())); }

    TEST_METHOD(swizzlesYXY) { assertComponents(2.0, 1.0, 2.0, yxy(given())); }

    TEST_METHOD(swizzlesYXZ) { assertComponents(2.0, 1.0, 3.0, yxz(given())); }

    TEST_METHOD(swizzlesYYX) { assertComponents(2.0, 2.0, 1.0, yyx(given())); }

    TEST_METHOD(swizzlesYYY) { assertComponents(2.0, 2.0, 2.0, yyy(given())); }

    TEST_METHOD(swizzlesYYZ) { assertComponents(2.0, 2.0, 3.0, yyz(given())); }

    TEST_METHOD(swizzlesYZX) { assertComponents(2.0, 3.0, 1.0, yzx(given())); }

    TEST_METHOD(swizzlesYZY) { assertComponents(2.0, 3.0, 2.0, yzy(given())); }

    TEST_METHOD(swizzlesYZZ) { assertComponents(2.0, 3.0, 3.0, yzz(given())); }

    TEST_METHOD(swizzlesZXX) { assertComponents(3.0, 1.0, 1.0, zxx(given())); }

    TEST_METHOD(swizzlesZXY) { assertComponents(3.0, 1.0, 2.0, zxy(given())); }

    TEST_METHOD(swizzlesZXZ) { assertComponents(3.0, 1.0, 3.0, zxz(given())); }

    TEST_METHOD(swizzlesZYX) { assertComponents(3.0, 2.0, 1.0, zyx(given())); }

    TEST_METHOD(swizzlesZYY) { assertComponents(3.0, 2.0, 2.0, zyy(given())); }

    TEST_METHOD(swizzlesZYZ) { assertComponents(3.0, 2.0, 3.0, zyz(given())); }

    TEST_METHOD(swizzlesZZX) { assertComponents(3.0, 3.0, 1.0, zzx(given())); }

    TEST_METHOD(swizzlesZZY) { assertComponents(3.0, 3.0, 2.0, zzy(given())); }

    TEST_METHOD(swizzlesZZZ) { assertComponents(3.0, 3.0, 3.0, zzz(given())); }
  };
}
