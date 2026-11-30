#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_BlendsTest) {
  public:
    static v_f32_3 a() {
      return v_f32_3(1.0f, 2.0f, 3.0f);
    }

    static v_f32_3 b() {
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

    TEST_METHOD(blendsEveryCombination) {
      assertComponents(1.0f, 2.0f, 3.0f, blend<false, false, false>(a(), b()));
      assertComponents(4.0f, 2.0f, 3.0f, blend<true, false, false>(a(), b()));
      assertComponents(1.0f, 5.0f, 3.0f, blend<false, true, false>(a(), b()));
      assertComponents(4.0f, 5.0f, 3.0f, blend<true, true, false>(a(), b()));
      assertComponents(1.0f, 2.0f, 6.0f, blend<false, false, true>(a(), b()));
      assertComponents(4.0f, 2.0f, 6.0f, blend<true, false, true>(a(), b()));
      assertComponents(1.0f, 5.0f, 6.0f, blend<false, true, true>(a(), b()));
      assertComponents(4.0f, 5.0f, 6.0f, blend<true, true, true>(a(), b()));
    }

    TEST_METHOD(blendsXOfFirstWithYZOfSecond) {
      assertComponents(1.0f, 5.0f, 6.0f, x_yz(a(), b()));
    }

    TEST_METHOD(blendsByFloatMask) {
      assertComponents(1.0f, 2.0f, 3.0f, blendMasked(a(), b(), MaskNone<v_f32_3>()));
      assertComponents(4.0f, 2.0f, 3.0f, blendMasked(a(), b(), MaskX<v_f32_3>()));
      assertComponents(1.0f, 5.0f, 6.0f, blendMasked(a(), b(), MaskYZ<v_f32_3>()));
      assertComponents(4.0f, 5.0f, 6.0f, blendMasked(a(), b(), MaskAll<v_f32_3>()));
    }

    TEST_METHOD(blendsByComparisonMask) {
      const v_f32_3 limit{2.0f, 2.0f, 2.0f};
      const v_f32_3::VectorBoolType mask = a() > limit; // only z
      assertComponents(1.0f, 2.0f, 6.0f, blendMasked(a(), b(), mask));
      assertComponents(4.0f, 5.0f, 3.0f, blendMasked(a(), b(), a() <= limit));
    }
  };
}
