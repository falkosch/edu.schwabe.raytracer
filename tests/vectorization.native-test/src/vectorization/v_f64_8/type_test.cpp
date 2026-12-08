#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_TypeTest) {
  public:
    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::X8, v_f64_8::SIZE, L"Size mismatch", LINE_INFO());
      Assert::AreEqual(VectorSizes::W, v_f64_8::HALF_SIZE, L"Half size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Float_64, v_f64_8::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_64, v_f64_8::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_f64_4, v_f64_8::HalfVectorType>, L"Half vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i64_8, v_f64_8::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::AreEqual(std::size_t{64}, sizeof(v_f64_8), L"sizeof mismatch", LINE_INFO());
    }

    TEST_METHOD(constructsZero) {
      assertLanes(
          [&](ASizeT) {
            return 0;
          },
          v_f64_8(), L"zero", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromAScalar) {
      assertLanes(
          [&](ASizeT) {
            return 7;
          },
          v_f64_8(Float_64{7}), L"scalar", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromComponents) {
      assertLanes(
          [&](const ASizeT i) {
            return i + 1;
          },
          v_f64_8(
              Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
          ),
          L"eight components", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i < 4 ? i + 1 : 0;
          },
          v_f64_8(Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}), L"four components", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromHalves) {
      const v_f64_4 lower(Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4});
      const v_f64_4 upper(Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8});
      assertLanes(
          [&](const ASizeT i) {
            return i + 1;
          },
          v_f64_8(lower, upper), L"two halves", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i % 4 + 1;
          },
          v_f64_8(lower), L"a half for both", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i % 4 + 1;
          },
          v_f64_8(lower.components), L"a packed half for both", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromAndStoresToMemory) {
      alignas(YMM_ALIGNMENT) std::array<Float_64, v_f64_8::SIZE> values{1, 2, 3, 4, 5, 6, 7, 8};
      const v_f64_8 given(values.data());
      assertLanes(
          [&](const ASizeT i) {
            return values[i];
          },
          given, L"loaded", LINE_INFO()
      );

      alignas(YMM_ALIGNMENT) std::array<Float_64, v_f64_8::SIZE> stored{};
      store(given, stored.data());
      Assert::IsTrue(values == stored, L"stored values", LINE_INFO());

      v_f64_8 vector;
      store(given, &vector);
      assertLanes(
          [&](const ASizeT i) {
            return values[i];
          },
          vector, L"stored vector", LINE_INFO()
      );

      v_f64_8::PackedType packed;
      store(given, &packed);
      assertLanes(
          [&](const ASizeT i) {
            return values[i];
          },
          v_f64_8(packed), L"stored packed type", LINE_INFO()
      );
    }

    TEST_METHOD(convertsFromAndAssignsThePackedType) {
      const v_f64_8 given(
          Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
      );
      const v_f64_8 converted = given.components;
      assertLanes(
          [&](const ASizeT i) {
            return i + 1;
          },
          converted, L"converted", LINE_INFO()
      );
      v_f64_8 assigned;
      assigned = given.components;
      assertLanes(
          [&](const ASizeT i) {
            return i + 1;
          },
          assigned, L"assigned", LINE_INFO()
      );
    }

    TEST_METHOD(readsAndWritesAtIndex) {
      v_f64_8 given(
          Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
      );
      for (auto i = 0; i < 8; ++i) {
        Assert::AreEqual(static_cast<Float_64>(i + 1), given[i], L"int index", LINE_INFO());
        given[i] = static_cast<Float_64>(-i);
        Assert::AreEqual(
            static_cast<Float_64>(-i), std::as_const(given)[static_cast<ASizeT>(i)], L"size index", LINE_INFO()
        );
      }
    }

    // the lanes hold anything until they are written: only what is written is checked
    TEST_METHOD(takesItsLanesAfterAnUninitializedConstruction) {
      v_f64_8 v(Uninitialized{});
      v = v_f64_8(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
      v[ASizeT{2}] = 30.0;
      Assert::AreEqual(1.0, v[ASizeT{0}], L"lane 0", LINE_INFO());
      Assert::AreEqual(30.0, v[ASizeT{2}], L"lane 2", LINE_INFO());
      Assert::AreEqual(8.0, v[ASizeT{7}], L"lane 7", LINE_INFO());
    }
  };
}
