#include "vectorization_tests.h"

#include <array>
#include <utility>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_TypeTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::Y, v_f32_2::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Float_32, v_f32_2::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_32, v_f32_2::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f32_2, v_f32_2::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_2, v_f32_2::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<PackedFloat4_128, v_f32_2::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::AreEqual(sizeof(PackedFloat4_128), sizeof(v_f32_2), L"One SSE register", LINE_INFO());
    }

    TEST_METHOD(isNotImplicitlyConvertibleFromOrToOtherComponentCounts) {
      Assert::IsFalse(std::is_convertible_v<v_f32_4, v_f32_2>, L"v_f32_4 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_f32_2, v_f32_4>, L"v_f32_2 converts implicitly to v_f32_4", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_f32_3, v_f32_2>, L"v_f32_3 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_f32_2, v_f32_3>, L"v_f32_2 converts implicitly to v_f32_3", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_f32_2, v_f32_4>, L"constructs from v_f32_4", LINE_INFO());
      Assert::IsFalse(
          std::is_constructible_v<v_f32_2, Float_32, Float_32, Float_32>, L"takes three components", LINE_INFO()
      );
    }

    TEST_METHOD(constructsZeroBroadcastAndFromXY) {
      assertComponents(0.0f, 0.0f, v_f32_2(), 0.0f, L"zero");
      Assert::IsTrue(allTrue(Zero<v_f32_2>() == v_f32_2()), L"Zero", LINE_INFO());
      assertComponents(2.5f, 2.5f, v_f32_2(2.5f), 0.0f, L"broadcast");
      assertComponents(1.0f, 2.0f, v_f32_2{1.0f, 2.0f}, 0.0f, L"x and y");
      const v_f32_2 given{1.0f, 2.0f};
      const v_f32_2 copy(given);
      assertComponents(1.0f, 2.0f, copy, 0.0f, L"copy");
    }

    TEST_METHOD(constructsFromThePackedTypeAndPointers) {
      const PackedFloat4_128 packed = _mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f);
      const v_f32_2 given(packed);
      assertComponents(1.0f, 2.0f, given, 0.0f, L"packed");
      assertComponents(1.0f, 2.0f, v_f32_2(&given), 0.0f, L"vector pointer");
      assertComponents(1.0f, 2.0f, v_f32_2(&packed), 0.0f, L"packed pointer");
      const v_f32_2 converted = packed;
      assertComponents(1.0f, 2.0f, converted, 0.0f, L"converted");
      v_f32_2 assigned;
      assigned = packed;
      assertComponents(1.0f, 2.0f, assigned, 0.0f, L"assigned");
    }

    TEST_METHOD(constructsFromUnalignedValueTypePtr) {
      // the two floats start one float behind an aligned address and end the buffer
      alignas(XMM_ALIGNMENT) const std::array given{9.0f, 1.0f, 2.0f};
      assertComponents(1.0f, 2.0f, v_f32_2{given.data() + 1});
    }

    TEST_METHOD(readsAndWritesAtIndex) {
      v_f32_2 actual{1.0f, 2.0f};
      Assert::AreEqual(1.0f, actual[VectorIndices::X], L"X", LINE_INFO());
      Assert::AreEqual(2.0f, std::as_const(actual)[1], L"Y", LINE_INFO());
      actual[VectorIndices::X] = 4.0f;
      actual[1] = 5.0f;
      assertComponents(4.0f, 5.0f, actual);
      Assert::IsTrue(&actual[0] + 1 == &actual[1], L"y is the second float", LINE_INFO());
    }

    TEST_METHOD(storesExactlyTwoFloats) {
      const auto given = withUpper(1.0f, 2.0f, 3.0f, 4.0f);
      v_f32_2 vector;
      store(given, &vector);
      assertComponents(1.0f, 2.0f, vector, 0.0f, L"vector");
      v_f32_2::PackedType packed;
      store(given, &packed);
      assertComponents(1.0f, 2.0f, v_f32_2{packed}, 0.0f, L"packed");
      std::array actual{9.0f, 9.0f, 9.0f, 9.0f};
      store(given, actual.data() + 1);
      Assert::IsTrue((std::array{9.0f, 1.0f, 2.0f, 9.0f}) == actual, L"stored values", LINE_INFO());
    }
  };
}
