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

    TEST_METHOD(divides32BitLanesTruncating) {
      // (as 64-bit integers: the lowest value by -1 wraps around in the lane)
      const auto quotient = [](const Int_64 a, const Int_64 b) {
        return b == 0 ? 0 : a / b;
      };
      const auto remainder = [](const Int_64 a, const Int_64 b) {
        return b == 0 ? a : a % b;
      };
      assertForSamplePairs<v_i32_4>(quotient, [](const v_i32_4 &a, const v_i32_4 &b) {
        return a / b;
      }, L"v_i32_4 quotient", LINE_INFO());
      assertForSamplePairs<v_i32_4>(remainder, [](const v_i32_4 &a, const v_i32_4 &b) {
        return a % b;
      }, L"v_i32_4 remainder", LINE_INFO());
      assertForSamplePairs<v_i32_8>(remainder, [](const v_i32_8 &a, const v_i32_8 &b) {
        return modulo(a, b);
      }, L"v_i32_8 remainder", LINE_INFO());
      assertForSamplePairs<v_ui32_4>(quotient, [](const v_ui32_4 &a, const v_ui32_4 &b) {
        return a / b;
      }, L"v_ui32_4 quotient", LINE_INFO());
      assertForSamplePairs<v_ui32_4>(remainder, [](const v_ui32_4 &a, const v_ui32_4 &b) {
        return a % b;
      }, L"v_ui32_4 remainder", LINE_INFO());
      assertForSamplePairs<v_ui32_8>(remainder, [](const v_ui32_8 &a, const v_ui32_8 &b) {
        return modulo(a, b);
      }, L"v_ui32_8 remainder", LINE_INFO());
    }
  };
#endif
}
