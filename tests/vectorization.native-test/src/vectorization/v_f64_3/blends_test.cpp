#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_BlendsTest) {
  public:
    static v_f64_3 a() {
      return v_f64_3(1.0, 2.0, 3.0);
    }

    static v_f64_3 b() {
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

    TEST_METHOD(blendsEveryCombination) {
      assertComponents(1.0, 2.0, 3.0, blend<false, false, false>(a(), b()));
      assertComponents(4.0, 2.0, 3.0, blend<true, false, false>(a(), b()));
      assertComponents(1.0, 5.0, 3.0, blend<false, true, false>(a(), b()));
      assertComponents(4.0, 5.0, 3.0, blend<true, true, false>(a(), b()));
      assertComponents(1.0, 2.0, 6.0, blend<false, false, true>(a(), b()));
      assertComponents(4.0, 2.0, 6.0, blend<true, false, true>(a(), b()));
      assertComponents(1.0, 5.0, 6.0, blend<false, true, true>(a(), b()));
      assertComponents(4.0, 5.0, 6.0, blend<true, true, true>(a(), b()));
    }

    TEST_METHOD(blendsXOfFirstWithYZOfSecond) { assertComponents(1.0, 5.0, 6.0, x_yz(a(), b())); }

    TEST_METHOD(blendsByFloatMask) {
      assertComponents(1.0, 2.0, 3.0, blendMasked(a(), b(), MaskNone<v_f64_3>()));
      assertComponents(4.0, 2.0, 3.0, blendMasked(a(), b(), MaskX<v_f64_3>()));
      assertComponents(1.0, 5.0, 6.0, blendMasked(a(), b(), MaskYZ<v_f64_3>()));
      assertComponents(4.0, 5.0, 6.0, blendMasked(a(), b(), MaskAll<v_f64_3>()));
    }

    TEST_METHOD(blendsByComparisonMask) {
      const v_f64_3 limit{2.0, 2.0, 2.0};
      const v_f64_3::VectorBoolType mask = a() > limit; // only z
      assertComponents(1.0, 2.0, 6.0, blendMasked(a(), b(), mask));
      assertComponents(4.0, 5.0, 3.0, blendMasked(a(), b(), a() <= limit));
    }
  };
}
