#include "vectorization_tests.h"

#include <array>
#include <utility>

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_TypeTest) {
  public:
    static void assertComponents(
        const v_ui32_2::ValueType expectedX, const v_ui32_2::ValueType expectedY, const v_ui32_2 &actual,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
    }

    // x and y with the given upper lanes
    static v_ui32_2 withZW(const UInt_32 x, const UInt_32 y, const UInt_32 z, const UInt_32 w) {
      return v_ui32_2(v_ui32_4(x, y, z, w).components);
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::Y, v_ui32_2::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<UInt_32, v_ui32_2::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui32_4::BoolType, v_ui32_2::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui32_2, v_ui32_2::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui32_2, v_ui32_2::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui32_4::PackedType, v_ui32_2::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::AreEqual(sizeof(v_ui32_4), sizeof(v_ui32_2), L"one SSE register", LINE_INFO());
    }

    TEST_METHOD(isNotImplicitlyConvertibleFromOrToFourComponents) {
      Assert::IsFalse(std::is_convertible_v<v_ui32_4, v_ui32_2>, L"v_ui32_4 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_ui32_2, v_ui32_4>, L"v_ui32_2 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_ui32_2, v_ui32_4>, L"constructs from v_ui32_4", LINE_INFO());
      Assert::IsFalse(
          std::is_constructible_v<v_ui32_2, UInt_32, UInt_32, UInt_32>, L"takes three components", LINE_INFO()
      );
    }

    TEST_METHOD(constructsZeroBroadcastAndFromXY) {
      assertComponents(0, 0, v_ui32_2(), L"zero");
      Assert::IsTrue(allTrue(Zero<v_ui32_2>() == v_ui32_2()), L"Zero", LINE_INFO());
      assertComponents(7, 7, v_ui32_2(UInt_32{7}), L"broadcast");
      assertComponents(1, 2, v_ui32_2(UInt_32{1}, UInt_32{2}), L"x and y");
    }

    TEST_METHOD(constructsFromThePackedTypeAndPointers) {
      const v_ui32_4 four(UInt_32{1}, UInt_32{2}, UInt_32{3}, UInt_32{4});
      const v_ui32_2 given(four.components);
      assertComponents(1, 2, given);
      assertComponents(1, 2, v_ui32_2(&given), L"vector pointer");
      assertComponents(1, 2, v_ui32_2(&four.components), L"packed pointer");
      v_ui32_2 assigned;
      assigned = four.components;
      assertComponents(1, 2, assigned, L"assigned");
    }

    TEST_METHOD(constructsFromUnalignedValueTypePtr) {
      // the two values start one value behind an aligned address and end the buffer
      alignas(XMM_ALIGNMENT) const std::array<UInt_32, 3> given{9, 1, 2};
      assertComponents(1, 2, v_ui32_2(given.data() + 1));
    }

    TEST_METHOD(readsAndWritesAtIndex) {
      v_ui32_2 actual = v_ui32_2(UInt_32{1}, UInt_32{2});
      Assert::AreEqual(UInt_32{1}, actual[VectorIndices::X], L"X", LINE_INFO());
      Assert::AreEqual(UInt_32{2}, std::as_const(actual)[1], L"Y", LINE_INFO());
      actual[VectorIndices::X] = 4;
      actual[1] = 5;
      assertComponents(4, 5, actual);
      Assert::IsTrue(&actual[0] + 1 == &actual[1], L"contiguous", LINE_INFO());
    }

    TEST_METHOD(storesExactlyTwoValues) {
      const auto given = withZW(1, 2, 3, 4);
      v_ui32_2 vector;
      store(given, &vector);
      assertComponents(1, 2, vector, L"vector");
      v_ui32_2::PackedType packed;
      store(given, &packed);
      assertComponents(1, 2, v_ui32_2(packed), L"packed");
      std::array<UInt_32, 4> actual{9, 9, 9, 9};
      store(given, actual.data() + 1);
      Assert::IsTrue((std::array<UInt_32, 4>{9, 1, 2, 9}) == actual, L"stored values", LINE_INFO());
    }
  };
}
