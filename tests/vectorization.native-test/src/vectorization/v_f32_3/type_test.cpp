#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_TypeTest) {
  public:
    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::Z, v_f32_3::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Float_32, v_f32_3::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_32, v_f32_3::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f32_3, v_f32_3::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_4, v_f32_3::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<PackedFloat4_128, v_f32_3::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::AreEqual(sizeof(PackedFloat4_128), sizeof(v_f32_3), L"One SSE register", LINE_INFO());
    }

    TEST_METHOD(isNotImplicitlyConvertibleFromOrToFourComponents) {
      Assert::IsFalse(std::is_convertible_v<v_f32_4, v_f32_3>, L"v_f32_4 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_f32_3, v_f32_4>, L"v_f32_3 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_f32_3, v_f32_4>, L"constructs from v_f32_4", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_f32_4, v_f32_3>, L"v_f32_4 constructs from it", LINE_INFO());
      Assert::IsFalse(
          std::is_constructible_v<v_f32_3, Float_32, Float_32, Float_32, Float_32>, L"takes four components",
          LINE_INFO()
      );
    }

    TEST_METHOD(constructsZero) {
      assertComponents(0.0f, 0.0f, 0.0f, v_f32_3());
      Assert::IsTrue(allTrue3(Zero<v_f32_3>() == v_f32_3()));
    }

    TEST_METHOD(constructsFromXYZ) {
      assertComponents(1.0f, 2.0f, 3.0f, v_f32_3{1.0f, 2.0f, 3.0f});
    }

    TEST_METHOD(constructsFromXY0) {
      assertComponents(1.0f, 2.0f, 0.0f, v_f32_3{1.0f, 2.0f});
    }

    TEST_METHOD(constructsCopy) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      const v_f32_3 actual{given};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(constructsFromPackedType) {
      const v_f32_3 actual{_mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f)};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(constructsBroadcastFromValueType) {
      assertComponents(7.0f, 7.0f, 7.0f, v_f32_3{7.0f});
    }

    TEST_METHOD(constructsFromVectorTypePtr) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      const v_f32_3 actual{&given};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(constructsFromPackedTypePtr) {
      const v_f32_3::PackedType given = _mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f);
      const v_f32_3 actual{&given};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(constructsFromValueTypePtr) {
      const std::array given{1.0f, 2.0f, 3.0f};
      const v_f32_3 actual{given.data()};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(constructsFromUnalignedValueTypePtr) {
      // the three floats start one float behind an aligned address and end the buffer
      alignas(XMM_ALIGNMENT) const std::array given{9.0f, 1.0f, 2.0f, 3.0f};
      const v_f32_3 actual{given.data() + 1};
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(implicitlyConvertsFromPackedType) {
      const v_f32_3::PackedType given = _mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f);
      const v_f32_3 actual = given;
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(assignsPackedType) {
      v_f32_3 actual;
      actual = _mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f);
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(readsAtIndex) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      Assert::AreEqual(1.0f, given[VectorIndices::X]);
      Assert::AreEqual(2.0f, given[VectorIndices::Y]);
      Assert::AreEqual(3.0f, given[VectorIndices::Z]);
      Assert::AreEqual(1.0f, given[0]);
      Assert::AreEqual(2.0f, given[1]);
      Assert::AreEqual(3.0f, given[2]);
    }

    TEST_METHOD(writesAtIndex) {
      v_f32_3 actual{1.0f, 2.0f, 3.0f};
      actual[VectorIndices::X] = 4.0f;
      actual[1] = 5.0f;
      actual[VectorIndices::Z] = 6.0f;
      assertComponents(4.0f, 5.0f, 6.0f, actual);
    }

    TEST_METHOD(componentsAreContiguousFloats) {
      v_f32_3 actual{1.0f, 2.0f, 3.0f};
      v_f32_3::ValueType *const values = &actual[0];
      values[1] = 5.0f;
      Assert::IsTrue(values + 2 == &actual[2], L"z is the third float", LINE_INFO());
      assertComponents(1.0f, 5.0f, 3.0f, actual);
    }

    TEST_METHOD(storesToVectorType) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      v_f32_3 actual;
      store(given, &actual);
      assertComponents(1.0f, 2.0f, 3.0f, actual);
    }

    TEST_METHOD(storesToPackedType) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      v_f32_3::PackedType actualPack;
      store(given, &actualPack);
      assertComponents(1.0f, 2.0f, 3.0f, v_f32_3{actualPack});
    }

    TEST_METHOD(storesExactlyThreeFloats) {
      const v_f32_3 given{_mm_set_ps(4.0f, 3.0f, 2.0f, 1.0f)};
      std::array actual{9.0f, 9.0f, 9.0f, 9.0f};
      store(given, actual.data());
      Assert::AreEqual(std::array{1.0f, 2.0f, 3.0f, 9.0f}, actual);
    }
  };
}
