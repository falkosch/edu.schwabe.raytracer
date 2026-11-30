#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_SwizzledBlendsTest) {
  public:
    // NaN in the fourth lanes: no swizzled blend may bring it into a component
    static v_f32_3 a() {
      return v_f32_3(_mm_set_ps(NotANumber<Float_32>(), 3.0f, 2.0f, 1.0f));
    }

    static v_f32_3 b() {
      return v_f32_3(_mm_set_ps(NotANumber<Float_32>(), 6.0f, 5.0f, 4.0f));
    }

    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(genericSwizzledBlendSwizzlesBothThenBlends) {
      // swizzled: a = (3, 1, 2), b = (6, 4, 5)
      assertComponents(
          3.0f, 4.0f, 2.0f,
          (swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, false, true, false>(a(), b()))
      );
      assertComponents(
          6.0f, 1.0f, 5.0f,
          (swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, true, false, true>(a(), b()))
      );
    }

    TEST_METHOD(namedSwizzledBlendsTakeTheFirstPartFromAAndTheSecondFromB) {
      assertComponents(1.0f, 1.0f, 4.0f, xx_x(a(), b()));
      assertComponents(1.0f, 2.0f, 4.0f, xy_x(a(), b()));
      assertComponents(1.0f, 2.0f, 5.0f, xy_y(a(), b()));
      assertComponents(2.0f, 3.0f, 4.0f, yz_x(a(), b()));
      assertComponents(1.0f, 4.0f, 5.0f, x_xy(a(), b()));
      assertComponents(3.0f, 4.0f, 5.0f, z_xy(a(), b()));
    }

    TEST_METHOD(swizzledBlendMaskedByFloatMask) {
      // swizzled: a = (2, 3, 1), b = (5, 6, 4)
      assertComponents(
          2.0f, 6.0f, 1.0f,
          (swizzledBlendMasked<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(a(), b(), MaskY<v_f32_3>()))
      );
    }

    TEST_METHOD(swizzledBlendMaskedByComparisonMask) {
      const v_f32_3::VectorBoolType mask = v_f32_3(1.0f, 0.0f, 1.0f) > Zero<v_f32_3>();
      assertComponents(
          5.0f, 3.0f, 4.0f,
          (swizzledBlendMasked<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(a(), b(), mask))
      );
    }
  };
}
