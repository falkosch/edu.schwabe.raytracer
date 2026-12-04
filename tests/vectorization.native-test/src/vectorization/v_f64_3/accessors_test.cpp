#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_AccessorsTest) {
  public:
    static v_f64_3 given() {
      return v_f64_3(1.0, 2.0, 3.0);
    }

    static void assertComponents(
        const v_f64_3::ValueType expectedX, const v_f64_3::ValueType expectedY, const v_f64_3::ValueType expectedZ,
        const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(readsComponentsByIndex) {
      Assert::AreEqual(1.0, component<VectorIndices::X>(given()));
      Assert::AreEqual(2.0, component<VectorIndices::Y>(given()));
      Assert::AreEqual(3.0, component<VectorIndices::Z>(given()));
    }

    TEST_METHOD(readsXYZ) {
      Assert::AreEqual(1.0, x(given()));
      Assert::AreEqual(2.0, y(given()));
      Assert::AreEqual(3.0, z(given()));
    }

    TEST_METHOD(readsX1X2X3) {
      Assert::AreEqual(1.0, x1(given()));
      Assert::AreEqual(2.0, x2(given()));
      Assert::AreEqual(3.0, x3(given()));
    }

    TEST_METHOD(replacesComponentsByIndex) {
      assertComponents(9.0, 2.0, 3.0, replaceComponent<VectorIndices::X>(given(), 9.0));
      assertComponents(1.0, 9.0, 3.0, replaceComponent<VectorIndices::Y>(given(), 9.0));
      assertComponents(1.0, 2.0, 9.0, replaceComponent<VectorIndices::Z>(given(), 9.0));
    }

    TEST_METHOD(replacesXYZ) {
      assertComponents(9.0, 2.0, 3.0, replaceX(given(), 9.0));
      assertComponents(1.0, 9.0, 3.0, replaceY(given(), 9.0));
      assertComponents(1.0, 2.0, 9.0, replaceZ(given(), 9.0));
    }

    TEST_METHOD(replacesX1X2X3) {
      assertComponents(9.0, 2.0, 3.0, replaceX1(given(), 9.0));
      assertComponents(1.0, 9.0, 3.0, replaceX2(given(), 9.0));
      assertComponents(1.0, 2.0, 9.0, replaceX3(given(), 9.0));
    }

    TEST_METHOD(replacesComponentAtRuntimeIndexWithScalar) {
      assertComponents(9.0, 2.0, 3.0, replaceComponent(given(), 9.0, VectorIndices::X));
      assertComponents(1.0, 9.0, 3.0, replaceComponent(given(), 9.0, VectorIndices::Y));
      assertComponents(1.0, 2.0, 9.0, replaceComponent(given(), 9.0, VectorIndices::Z));
    }

    TEST_METHOD(replacesComponentAtRuntimeIndexWithTheSameComponentOfAVector) {
      const v_f64_3 replacement{7.0, 8.0, 9.0};
      assertComponents(7.0, 2.0, 3.0, replaceComponent(given(), replacement, VectorIndices::X));
      assertComponents(1.0, 8.0, 3.0, replaceComponent(given(), replacement, VectorIndices::Y));
      assertComponents(1.0, 2.0, 9.0, replaceComponent(given(), replacement, VectorIndices::Z));
    }
  };
}
