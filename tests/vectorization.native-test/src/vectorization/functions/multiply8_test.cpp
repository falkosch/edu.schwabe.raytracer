#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(Multiply8Test) {
  public:
    TEST_METHOD(multiplies128BitsOfEitherSignedness) {
      assertForSamplePairs<v_i8_16>(
          [](const Int_64 a, const Int_64 b) {
            return a * b;
          },
          [](const v_i8_16 &a, const v_i8_16 &b) {
            return v_i8_16(multiply8(a.components, b.components));
          },
          L"signed", LINE_INFO()
      );
      assertForSamplePairs<v_ui8_16>(
          [](const Int_64 a, const Int_64 b) {
            return a * b;
          },
          [](const v_ui8_16 &a, const v_ui8_16 &b) {
            return v_ui8_16(multiply8(a.components, b.components));
          },
          L"unsigned", LINE_INFO()
      );
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(multiplies256BitsOfEitherSignedness) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a * b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return std::bit_cast<v_i8_32>(
                multiply8(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"signed", LINE_INFO()
      );
      assertForSamplePairs<v_ui8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a * b;
          },
          [](const v_ui8_32 &a, const v_ui8_32 &b) {
            return std::bit_cast<v_ui8_32>(
                multiply8(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
            );
          },
          L"unsigned", LINE_INFO()
      );
    }
#endif
  };
}
