#include "vectorization_tests.h"

#include <array>

namespace vectorization::test {
  TEST_CLASS(v_f64_4x4_TypeTest) {
  public:
    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(ASizeT{4}, v_f64_4x4::SIZE_SOA, L"SIZE_SOA mismatch", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, v_f64_4x4::SIZE_AOS, L"SIZE_AOS mismatch", LINE_INFO());
      Assert::AreEqual(ASizeT{16}, v_f64_4x4::SIZE, L"SIZE mismatch", LINE_INFO());

      Assert::IsTrue(std::is_same_v<v_f64_4, v_f64_4x4::SOAVectorType>, L"SOA vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4, v_f64_4x4::AOSVectorType>, L"AOS vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4::PackedType, v_f64_4x4::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4::ValueType, v_f64_4x4::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4::BoolType, v_f64_4x4::BoolType>, L"Bool type mismatch", LINE_INFO());
    }

    TEST_METHOD(defaultConstructsAllZero) {
      const v_f64_4x4 actual{};

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{0.0}), L"soaX should be zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{0.0}), L"soaY should be zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{0.0}), L"soaZ should be zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{0.0}), L"soaW should be zero", LINE_INFO());
    }

    TEST_METHOD(constructsFromFourPackedTypes) {
      const auto packedX = v_f64_4(1.0, 5.0, 9.0, 13.0).components;
      const auto packedY = v_f64_4(2.0, 6.0, 10.0, 14.0).components;
      const auto packedZ = v_f64_4(3.0, 7.0, 11.0, 15.0).components;
      const auto packedW = v_f64_4(4.0, 8.0, 12.0, 16.0).components;

      const v_f64_4x4 actual{packedX, packedY, packedZ, packedW};

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{1.0, 5.0, 9.0, 13.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{2.0, 6.0, 10.0, 14.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{3.0, 7.0, 11.0, 15.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{4.0, 8.0, 12.0, 16.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(constructsFromFourSoaVectors) {
      const v_f64_4 soaX{1.0, 5.0, 9.0, 13.0};
      const v_f64_4 soaY{2.0, 6.0, 10.0, 14.0};
      const v_f64_4 soaZ{3.0, 7.0, 11.0, 15.0};
      const v_f64_4 soaW{4.0, 8.0, 12.0, 16.0};

      const v_f64_4x4 actual{soaX, soaY, soaZ, soaW};

      Assert::IsTrue(allTrue(actual.soaX == soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == soaW), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(broadcastsSingleAosVectorIntoEachSoaSlot) {
      const v_f64_4 aos{1.0, 2.0, 3.0, 4.0};

      const v_f64_4x4 actual{aos};

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{1.0}), L"soaX broadcast mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{2.0}), L"soaY broadcast mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{3.0}), L"soaZ broadcast mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{4.0}), L"soaW broadcast mismatch", LINE_INFO());
    }

    TEST_METHOD(constructsFromValuePointer) {
      alignas(YMM_ALIGNMENT) constexpr std::array<v_f64_4x4::ValueType, v_f64_4x4::SIZE> seed{
          1.0, 5.0, 9.0,  13.0, // soaX
          2.0, 6.0, 10.0, 14.0, // soaY
          3.0, 7.0, 11.0, 15.0, // soaZ
          4.0, 8.0, 12.0, 16.0  // soaW
      };

      const v_f64_4x4 actual{seed.data()};

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{1.0, 5.0, 9.0, 13.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{2.0, 6.0, 10.0, 14.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{3.0, 7.0, 11.0, 15.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{4.0, 8.0, 12.0, 16.0}), L"soaW mismatch", LINE_INFO());
    }
  };
}
