#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(DivideTest) {
  public:
    TEST_METHOD(dividesSigned8BitLanesTruncating) {
      assertForSamplePairs<v_i8_16>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_i8_16 &a, const v_i8_16 &b) {
            return v_i8_16(divideSigned8(a.components, b.components));
          },
          L"128 bits", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return std::bit_cast<v_i8_32>(
                divideSigned8(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"256 bits", LINE_INFO()
      );
    }

    TEST_METHOD(dividesUnsigned8BitLanesTruncating) {
      assertForSamplePairs<v_ui8_16>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_ui8_16 &a, const v_ui8_16 &b) {
            return v_ui8_16(divideUnsigned8(a.components, b.components));
          },
          L"128 bits", LINE_INFO()
      );
      assertForSamplePairs<v_ui8_32>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_ui8_32 &a, const v_ui8_32 &b) {
            return std::bit_cast<v_ui8_32>(
                divideUnsigned8(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"256 bits", LINE_INFO()
      );
    }

    TEST_METHOD(dividesSigned16BitLanesTruncating) {
      assertForSamplePairs<v_i16_8>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_i16_8 &a, const v_i16_8 &b) {
            return v_i16_8(divideSigned16(a.components, b.components));
          },
          L"128 bits", LINE_INFO()
      );
      assertForSamplePairs<v_i16_16>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_i16_16 &a, const v_i16_16 &b) {
            return std::bit_cast<v_i16_16>(
                divideSigned16(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"256 bits", LINE_INFO()
      );
    }

    TEST_METHOD(dividesUnsigned16BitLanesTruncating) {
      assertForSamplePairs<v_ui16_8>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_ui16_8 &a, const v_ui16_8 &b) {
            return v_ui16_8(divideUnsigned16(a.components, b.components));
          },
          L"128 bits", LINE_INFO()
      );
      assertForSamplePairs<v_ui16_16>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_ui16_16 &a, const v_ui16_16 &b) {
            return std::bit_cast<v_ui16_16>(
                divideUnsigned16(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"256 bits", LINE_INFO()
      );
    }
  };
#endif
}
