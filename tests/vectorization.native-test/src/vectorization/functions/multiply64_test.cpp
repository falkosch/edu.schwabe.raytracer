#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(Multiply64Test) {
  public:
    TEST_METHOD(multipliesLikeTheScalarProductWrappingAround) {
      const auto reference = [](const Int_64 a, const Int_64 b) {
        return static_cast<Int_64>(static_cast<UInt_64>(a) * static_cast<UInt_64>(b));
      };
      const auto product = [](const auto &a, const auto &b) {
        return a * b;
      };
      assertForSamplePairs<v_i64_2>(reference, product, L"v_i64_2", LINE_INFO());
      assertForSamplePairs<v_ui64_2>(reference, product, L"v_ui64_2", LINE_INFO());
      assertForSamplePairs<v_i64_4>(reference, product, L"v_i64_4", LINE_INFO());
      assertForSamplePairs<v_ui64_4>(reference, product, L"v_ui64_4", LINE_INFO());
    }
  };
}
