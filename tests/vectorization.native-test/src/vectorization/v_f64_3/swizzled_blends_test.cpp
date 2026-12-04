#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_SwizzledBlendsTest) {
  public:
    // NaN in the fourth lanes: no swizzled blend may bring it into a component
    static v_f64_3 a() {
      return v_f64_3(v_f64_4(1.0, 2.0, 3.0, NotANumber<Float_64>()).components);
    }

    static v_f64_3 b() {
      return v_f64_3(v_f64_4(4.0, 5.0, 6.0, NotANumber<Float_64>()).components);
    }

    static void assertComponents(
        const v_f64_3::ValueType expectedX, const v_f64_3::ValueType expectedY, const v_f64_3::ValueType expectedZ,
        const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(genericSwizzledBlendSwizzlesBothThenBlends) {
      // swizzled: a = (3, 1, 2), b = (6, 4, 5)
      assertComponents(
          3.0, 4.0, 2.0,
          (swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, false, true, false>(a(), b()))
      );
      assertComponents(
          6.0, 1.0, 5.0,
          (swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, true, false, true>(a(), b()))
      );
    }

    TEST_METHOD(namedSwizzledBlendsTakeTheFirstPartFromAAndTheSecondFromB) {
      assertComponents(1.0, 1.0, 4.0, xx_x(a(), b()));
      assertComponents(1.0, 2.0, 4.0, xy_x(a(), b()));
      assertComponents(1.0, 2.0, 5.0, xy_y(a(), b()));
      assertComponents(2.0, 3.0, 4.0, yz_x(a(), b()));
      assertComponents(1.0, 4.0, 5.0, x_xy(a(), b()));
      assertComponents(3.0, 4.0, 5.0, z_xy(a(), b()));
    }

    TEST_METHOD(swizzledBlendMaskedByFloatMask) {
      // swizzled: a = (2, 3, 1), b = (5, 6, 4)
      assertComponents(
          2.0, 6.0, 1.0,
          (swizzledBlendMasked<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(a(), b(), MaskY<v_f64_3>()))
      );
    }

    TEST_METHOD(swizzledBlendMaskedByComparisonMask) {
      const v_f64_3::VectorBoolType mask = v_f64_3(1.0, 0.0, 1.0) > Zero<v_f64_3>();
      assertComponents(
          5.0, 3.0, 4.0, (swizzledBlendMasked<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(a(), b(), mask))
      );
    }
  };
}
