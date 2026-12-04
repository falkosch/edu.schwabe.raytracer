#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_TypeTest) {
  public:
    static void assertComponents(
        const v_f64_3::ValueType expectedX, const v_f64_3::ValueType expectedY, const v_f64_3::ValueType expectedZ,
        const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::Z, v_f64_3::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Float_64, v_f64_3::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_64, v_f64_3::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_3, v_f64_3::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i64_3, v_f64_3::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4::PackedType, v_f64_3::PackedType>, L"Packed type mismatch", LINE_INFO());
      Assert::AreEqual(sizeof(v_f64_4::PackedType), sizeof(v_f64_3), L"One AVX register", LINE_INFO());
    }

    TEST_METHOD(isNotImplicitlyConvertibleFromOrToFourComponents) {
      Assert::IsFalse(std::is_convertible_v<v_f64_4, v_f64_3>, L"v_f64_4 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_convertible_v<v_f64_3, v_f64_4>, L"v_f64_3 converts implicitly", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_f64_3, v_f64_4>, L"constructs from v_f64_4", LINE_INFO());
      Assert::IsFalse(std::is_constructible_v<v_f64_4, v_f64_3>, L"v_f64_4 constructs from it", LINE_INFO());
      Assert::IsFalse(
          std::is_constructible_v<v_f64_3, Float_64, Float_64, Float_64, Float_64>, L"takes four components",
          LINE_INFO()
      );
    }

    TEST_METHOD(constructsZero) {
      assertComponents(0.0, 0.0, 0.0, v_f64_3());
      Assert::IsTrue(allTrue(Zero<v_f64_3>() == v_f64_3()));
    }

    TEST_METHOD(constructsFromXYZ) { assertComponents(1.0, 2.0, 3.0, v_f64_3{1.0, 2.0, 3.0}); }

    TEST_METHOD(constructsFromXY0) { assertComponents(1.0, 2.0, 0.0, v_f64_3{1.0, 2.0}); }

    TEST_METHOD(constructsCopy) {
      const v_f64_3 given{1.0, 2.0, 3.0};
      const v_f64_3 actual{given};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(constructsFromPackedType) {
      const v_f64_3 actual{v_f64_4(1.0, 2.0, 3.0, 4.0).components};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(constructsBroadcastFromValueType) { assertComponents(7.0, 7.0, 7.0, v_f64_3{7.0}); }

    TEST_METHOD(constructsFromVectorTypePtr) {
      const v_f64_3 given{1.0, 2.0, 3.0};
      const v_f64_3 actual{&given};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(constructsFromPackedTypePtr) {
      const v_f64_3::PackedType given = v_f64_4(1.0, 2.0, 3.0, 4.0).components;
      const v_f64_3 actual{&given};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(constructsFromValueTypePtr) {
      const std::array given{1.0, 2.0, 3.0};
      const v_f64_3 actual{given.data()};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(constructsFromUnalignedValueTypePtr) {
      // the three floats start one double behind an aligned address and end the buffer
      alignas(YMM_ALIGNMENT) const std::array given{9.0, 1.0, 2.0, 3.0};
      const v_f64_3 actual{given.data() + 1};
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(implicitlyConvertsFromPackedType) {
      const v_f64_3::PackedType given = v_f64_4(1.0, 2.0, 3.0, 4.0).components;
      const v_f64_3 actual = given;
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(assignsPackedType) {
      v_f64_3 actual;
      actual = v_f64_4(1.0, 2.0, 3.0, 4.0).components;
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(readsAtIndex) {
      const v_f64_3 given{1.0, 2.0, 3.0};
      Assert::AreEqual(1.0, given[VectorIndices::X]);
      Assert::AreEqual(2.0, given[VectorIndices::Y]);
      Assert::AreEqual(3.0, given[VectorIndices::Z]);
      Assert::AreEqual(1.0, given[0]);
      Assert::AreEqual(2.0, given[1]);
      Assert::AreEqual(3.0, given[2]);
    }

    TEST_METHOD(writesAtIndex) {
      v_f64_3 actual{1.0, 2.0, 3.0};
      actual[VectorIndices::X] = 4.0;
      actual[1] = 5.0;
      actual[VectorIndices::Z] = 6.0;
      assertComponents(4.0, 5.0, 6.0, actual);
    }

    TEST_METHOD(componentsAreContiguousFloats) {
      v_f64_3 actual{1.0, 2.0, 3.0};
      v_f64_3::ValueType *const values = &actual[0];
      values[1] = 5.0;
      Assert::IsTrue(values + 2 == &actual[2], L"z is the third double", LINE_INFO());
      assertComponents(1.0, 5.0, 3.0, actual);
    }

    TEST_METHOD(storesToVectorType) {
      const v_f64_3 given{1.0, 2.0, 3.0};
      v_f64_3 actual;
      store(given, &actual);
      assertComponents(1.0, 2.0, 3.0, actual);
    }

    TEST_METHOD(storesToPackedType) {
      const v_f64_3 given{1.0, 2.0, 3.0};
      v_f64_3::PackedType actualPack;
      store(given, &actualPack);
      assertComponents(1.0, 2.0, 3.0, v_f64_3{actualPack});
    }

    TEST_METHOD(storesExactlyThreeFloats) {
      const v_f64_3 given{v_f64_4(1.0, 2.0, 3.0, 4.0).components};
      std::array actual{9.0, 9.0, 9.0, 9.0};
      store(given, actual.data());
      Assert::AreEqual(std::array{1.0, 2.0, 3.0, 9.0}, actual);
    }
  };
}
