#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_AccessorsTest) {
  public:
    static v_f32_3 given() {
      return v_f32_3(1.0f, 2.0f, 3.0f);
    }

    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(readsComponentsByIndex) {
      Assert::AreEqual(1.0f, component<VectorIndices::X>(given()));
      Assert::AreEqual(2.0f, component<VectorIndices::Y>(given()));
      Assert::AreEqual(3.0f, component<VectorIndices::Z>(given()));
    }

    TEST_METHOD(readsXYZ) {
      Assert::AreEqual(1.0f, x(given()));
      Assert::AreEqual(2.0f, y(given()));
      Assert::AreEqual(3.0f, z(given()));
    }

    TEST_METHOD(readsX1X2X3) {
      Assert::AreEqual(1.0f, x1(given()));
      Assert::AreEqual(2.0f, x2(given()));
      Assert::AreEqual(3.0f, x3(given()));
    }

    TEST_METHOD(replacesComponentsByIndex) {
      assertComponents(9.0f, 2.0f, 3.0f, replaceComponent<VectorIndices::X>(given(), 9.0f));
      assertComponents(1.0f, 9.0f, 3.0f, replaceComponent<VectorIndices::Y>(given(), 9.0f));
      assertComponents(1.0f, 2.0f, 9.0f, replaceComponent<VectorIndices::Z>(given(), 9.0f));
    }

    TEST_METHOD(replacesXYZ) {
      assertComponents(9.0f, 2.0f, 3.0f, replaceX(given(), 9.0f));
      assertComponents(1.0f, 9.0f, 3.0f, replaceY(given(), 9.0f));
      assertComponents(1.0f, 2.0f, 9.0f, replaceZ(given(), 9.0f));
    }

    TEST_METHOD(replacesX1X2X3) {
      assertComponents(9.0f, 2.0f, 3.0f, replaceX1(given(), 9.0f));
      assertComponents(1.0f, 9.0f, 3.0f, replaceX2(given(), 9.0f));
      assertComponents(1.0f, 2.0f, 9.0f, replaceX3(given(), 9.0f));
    }

    TEST_METHOD(replacesComponentAtRuntimeIndexWithScalar) {
      assertComponents(9.0f, 2.0f, 3.0f, replaceComponent(given(), 9.0f, VectorIndices::X));
      assertComponents(1.0f, 9.0f, 3.0f, replaceComponent(given(), 9.0f, VectorIndices::Y));
      assertComponents(1.0f, 2.0f, 9.0f, replaceComponent(given(), 9.0f, VectorIndices::Z));
    }

    TEST_METHOD(replacesComponentAtRuntimeIndexWithTheSameComponentOfAVector) {
      const v_f32_3 replacement{7.0f, 8.0f, 9.0f};
      assertComponents(7.0f, 2.0f, 3.0f, replaceComponent(given(), replacement, VectorIndices::X));
      assertComponents(1.0f, 8.0f, 3.0f, replaceComponent(given(), replacement, VectorIndices::Y));
      assertComponents(1.0f, 2.0f, 9.0f, replaceComponent(given(), replacement, VectorIndices::Z));
    }
  };
}
