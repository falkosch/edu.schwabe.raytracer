#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(ApiTypeDefinitionsTest) {
  public:
    template <typename Expected, typename Actual>
    static void assertSame(const wchar_t *message) {
      Assert::IsTrue(std::is_same_v<Expected, Actual>, message, LINE_INFO());
    }

    TEST_METHOD(defaultPrecisionAliasesNameItsTypes) {
#ifdef VECTORIZATION_HIGH_PRECISION
      assertSame<Float_64, Float>(L"Float");
      assertSame<Int_64, Int>(L"Int");
      assertSame<UInt_64, UInt>(L"UInt");
      assertSame<v_f64_2, Float2>(L"Float2");
      assertSame<v_f64_3, Float3>(L"Float3");
      assertSame<v_f64_4, Float4>(L"Float4");
      assertSame<v_f64_8, Float8>(L"Float8");
      assertSame<v_f64_3x4, Float3x4>(L"Float3x4");
      assertSame<v_f64_3x8, Float3x8>(L"Float3x8");
      assertSame<v_f64_4x4, Float4x4>(L"Float4x4");
      assertSame<v_f64_4x8, Float4x8>(L"Float4x8");
      assertSame<v_i64_2, Int2>(L"Int2");
      assertSame<v_i64_3, Int3>(L"Int3");
      assertSame<v_i64_4, Int4>(L"Int4");
      assertSame<v_i64_8, Int8>(L"Int8");
      assertSame<v_ui64_2, UInt2>(L"UInt2");
      assertSame<v_ui64_3, UInt3>(L"UInt3");
      assertSame<v_ui64_4, UInt4>(L"UInt4");
      assertSame<v_ui64_8, UInt8>(L"UInt8");
      assertSame<m_f64_4x4, MFloat4x4>(L"MFloat4x4");
      assertSame<m_i64_4x4, MInt4x4>(L"MInt4x4");
      assertSame<m_ui64_4x4, MUInt4x4>(L"MUInt4x4");
#else
      assertSame<Float_32, Float>(L"Float");
      assertSame<Int_32, Int>(L"Int");
      assertSame<UInt_32, UInt>(L"UInt");
      assertSame<v_f32_2, Float2>(L"Float2");
      assertSame<v_f32_3, Float3>(L"Float3");
      assertSame<v_f32_4, Float4>(L"Float4");
      assertSame<v_f32_8, Float8>(L"Float8");
      assertSame<v_f32_3x4, Float3x4>(L"Float3x4");
      assertSame<v_f32_3x8, Float3x8>(L"Float3x8");
      assertSame<v_f32_4x4, Float4x4>(L"Float4x4");
      assertSame<v_f32_4x8, Float4x8>(L"Float4x8");
      assertSame<v_i32_2, Int2>(L"Int2");
      assertSame<v_i32_3, Int3>(L"Int3");
      assertSame<v_i32_4, Int4>(L"Int4");
      assertSame<v_i32_8, Int8>(L"Int8");
      assertSame<v_ui32_2, UInt2>(L"UInt2");
      assertSame<v_ui32_3, UInt3>(L"UInt3");
      assertSame<v_ui32_4, UInt4>(L"UInt4");
      assertSame<v_ui32_8, UInt8>(L"UInt8");
      assertSame<m_f32_4x4, MFloat4x4>(L"MFloat4x4");
      assertSame<m_i32_4x4, MInt4x4>(L"MInt4x4");
      assertSame<m_ui32_4x4, MUInt4x4>(L"MUInt4x4");
#endif
    }

    TEST_METHOD(defaultPrecisionVectorsHoldTheirScalars) {
      assertSame<Float, Float2::ValueType>(L"Float2's lanes");
      assertSame<Float, Float4::ValueType>(L"Float4's lanes");
      assertSame<Float, Float3::ValueType>(L"Float3's lanes");
      assertSame<Float, Float8::ValueType>(L"Float8's lanes");
      assertSame<Float, MFloat4x4::ValueType>(L"MFloat4x4's elements");
      assertSame<Int, Int4::ValueType>(L"Int4's lanes");
      assertSame<Int, Int8::ValueType>(L"Int8's lanes");
      assertSame<UInt, UInt4::ValueType>(L"UInt4's lanes");
      assertSame<UInt, UInt8::ValueType>(L"UInt8's lanes");
    }

    TEST_METHOD(bothPrecisionsAreAvailable) {
      assertSame<v_f32_2, Float2_32>(L"Float2_32");
      assertSame<v_f32_3, Float3_32>(L"Float3_32");
      assertSame<v_f32_3x4, Float3x4_32>(L"Float3x4_32");
      assertSame<v_f32_3x8, Float3x8_32>(L"Float3x8_32");
      assertSame<v_f32_4x4, Float4x4_32>(L"Float4x4_32");
      assertSame<v_f32_4x8, Float4x8_32>(L"Float4x8_32");
      assertSame<v_f64_2, Float2_64>(L"Float2_64");
      assertSame<v_f64_3, Float3_64>(L"Float3_64");
      assertSame<v_f64_3x4, Float3x4_64>(L"Float3x4_64");
      assertSame<v_f64_3x8, Float3x8_64>(L"Float3x8_64");
      assertSame<v_f64_4x4, Float4x4_64>(L"Float4x4_64");
      assertSame<v_f64_4x8, Float4x8_64>(L"Float4x8_64");
    }
  };
}
