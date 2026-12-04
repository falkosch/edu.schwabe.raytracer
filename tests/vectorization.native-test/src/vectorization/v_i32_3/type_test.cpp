#include "vectorization_tests.h"

#include <array>
#include <utility>

namespace vectorization::test {
  TEST_CLASS(v_i32_3_TypeTest) {
  public:
    static void assertComponents(
        const v_i32_3::ValueType expectedX, const v_i32_3::ValueType expectedY, const v_i32_3::ValueType expectedZ,
        const v_i32_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_i32_3 withW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_3(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::Z, v_i32_3::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_32, v_i32_3::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_4::BoolType, v_i32_3::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_3, v_i32_3::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_3, v_i32_3::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_4::PackedType, v_i32_3::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::AreEqual(sizeof(v_i32_4), sizeof(v_i32_3), L"the four-lane type's register(s)", LINE_INFO());
    }

    TEST_METHOD(isNotImplicitlyConvertibleFromOrToFourComponents) {
      Assert::IsFalse(std::is_convertible_v<v_i32_4, v_i32_3>, L"v_i32_4 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_i32_3, v_i32_4>, L"v_i32_3 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_i32_3, v_i32_4>, L"constructs from v_i32_4", LINE_INFO());
      Assert::IsFalse(
          std::is_constructible_v<v_i32_3, Int_32, Int_32, Int_32, Int_32>, L"takes four components", LINE_INFO()
      );
    }

    TEST_METHOD(constructsZero) {
      assertComponents(0, 0, 0, v_i32_3());
      Assert::IsTrue(allTrue(Zero<v_i32_3>() == v_i32_3()), L"Zero", LINE_INFO());
    }

    TEST_METHOD(constructsFromXYZAndXY0) {
      assertComponents(1, 2, 3, v_i32_3(Int_32{1}, Int_32{2}, Int_32{3}));
      assertComponents(1, 2, 0, v_i32_3(Int_32{1}, Int_32{2}));
    }

    TEST_METHOD(constructsBroadcastFromValueType) { assertComponents(7, 7, 7, v_i32_3(Int_32{7})); }

    TEST_METHOD(constructsFromThePackedTypeAndPointers) {
      const v_i32_4 four(Int_32{1}, Int_32{2}, Int_32{3}, Int_32{4});
      const v_i32_3 given(four.components);
      assertComponents(1, 2, 3, given);
      assertComponents(1, 2, 3, v_i32_3(&given), L"vector pointer");
      assertComponents(1, 2, 3, v_i32_3(&four.components), L"packed pointer");
      v_i32_3 assigned;
      assigned = four.components;
      assertComponents(1, 2, 3, assigned, L"assigned");
    }

    TEST_METHOD(constructsFromUnalignedValueTypePtr) {
      // the three values start one value behind an aligned address and end the buffer
      alignas(YMM_ALIGNMENT) const std::array<Int_32, 4> given{9, 1, 2, 3};
      assertComponents(1, 2, 3, v_i32_3(given.data() + 1));
    }

    TEST_METHOD(readsAndWritesAtIndex) {
      v_i32_3 actual = v_i32_3(Int_32{1}, Int_32{2}, Int_32{3});
      Assert::AreEqual(Int_32{1}, actual[VectorIndices::X], L"X", LINE_INFO());
      Assert::AreEqual(Int_32{2}, actual[1], L"Y", LINE_INFO());
      Assert::AreEqual(Int_32{3}, std::as_const(actual)[VectorIndices::Z], L"Z", LINE_INFO());
      actual[VectorIndices::X] = 4;
      actual[1] = 5;
      actual[VectorIndices::Z] = 6;
      assertComponents(4, 5, 6, actual);
      Assert::IsTrue(&actual[0] + 2 == &actual[2], L"contiguous", LINE_INFO());
    }

    TEST_METHOD(storesToVectorAndPackedType) {
      const v_i32_3 given = v_i32_3(Int_32{1}, Int_32{2}, Int_32{3});
      v_i32_3 vector;
      store(given, &vector);
      assertComponents(1, 2, 3, vector, L"vector");
      v_i32_3::PackedType packed;
      store(given, &packed);
      assertComponents(1, 2, 3, v_i32_3(packed), L"packed");
    }

    TEST_METHOD(storesExactlyThreeValues) {
      const auto given = withW(1, 2, 3, 4);
      std::array<Int_32, 5> actual{9, 9, 9, 9, 9};
      store(given, actual.data() + 1);
      Assert::IsTrue((std::array<Int_32, 5>{9, 1, 2, 3, 9}) == actual, L"stored values", LINE_INFO());
    }
  };
}
