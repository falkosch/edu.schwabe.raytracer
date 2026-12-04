#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui8_32_TypeTest) {
  public:
    // distinct values, large in the odd lanes
    static v_ui8_32 givenLanes() {
      return lanesOf<v_ui8_32>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<UInt_8>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::X32, v_ui8_32::SIZE, L"Size mismatch", LINE_INFO());
      Assert::AreEqual(
          sizeof(v_ui8_32::ValueType) * v_ui8_32::SIZE, sizeof(v_ui8_32), L"Memory size mismatch", LINE_INFO()
      );
      Assert::IsTrue(std::is_same_v<UInt_8, v_ui8_32::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<UInt_8, v_ui8_32::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui8_32, v_ui8_32::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui8_32, v_ui8_32::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::AreEqual(VectorSizes::X16, v_ui8_32::HALF_SIZE, L"Half size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui8_16, v_ui8_32::HalfVectorType>, L"Half vector type mismatch", LINE_INFO());
    }

    TEST_METHOD(apiAliasMatchesType) {
      Assert::IsTrue(std::is_same_v<UInt32_8, v_ui8_32>, L"UInt32_8 alias", LINE_INFO());
    }

    TEST_METHOD(constructsZero) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          v_ui8_32(), L"default constructor", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromAllLanes) {
      const v_ui8_32 actual(
          1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
          31, 32
      );
      assertLanes(
          [](const ASizeT i) {
            return i + 1;
          },
          actual, L"constructor by lanes", LINE_INFO()
      );
    }

    TEST_METHOD(constructsBroadcastFromValueType) {
      const v_ui8_32 actual(v_ui8_32::ValueType{200});
      assertLanes(
          [](ASizeT) {
            return 200;
          },
          actual, L"broadcast", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromValueTypePtr) {
      alignas(YMM_ALIGNMENT) const std::array<UInt_8, 32> given{1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11,
                                                                12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                                                23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
      assertLanes(
          [&](const ASizeT i) {
            return given[i];
          },
          v_ui8_32(given.data()), L"constructor by pointer", LINE_INFO()
      );
    }

    TEST_METHOD(constructsAndAssignsPackedType) {
      const auto given = givenLanes();
      const v_ui8_32 constructed(given.components);
      assertLanes(givenLane, constructed, L"constructed from the packed type", LINE_INFO());
      v_ui8_32 assigned;
      assigned = given.components;
      assertLanes(givenLane, assigned, L"assigned from the packed type", LINE_INFO());
    }

    TEST_METHOD(constructsFromHalves) {
      const auto lower = lanesOf<v_ui8_16>([](const ASizeT i) {
        return i + 1;
      });
      const auto upper = lanesOf<v_ui8_16>([](const ASizeT i) {
        return i + 101;
      });
      assertLanes(
          [](const ASizeT i) {
            return i < v_ui8_32::HALF_SIZE ? i + 1 : i - v_ui8_32::HALF_SIZE + 101;
          },
          v_ui8_32(lower, upper), L"lower and upper half", LINE_INFO()
      );
    }

    TEST_METHOD(constructsBroadcastFromHalf) {
      const auto half = lanesOf<v_ui8_16>([](const ASizeT i) {
        return i + 1;
      });
      const auto expected = [](const ASizeT i) {
        return i % v_ui8_32::HALF_SIZE + 1;
      };
      assertLanes(expected, v_ui8_32(half), L"broadcast half vector", LINE_INFO());
      assertLanes(expected, v_ui8_32(half.components), L"broadcast packed half", LINE_INFO());
    }

    TEST_METHOD(readsAndWritesByIndex) {
      auto actual = givenLanes();
      const auto &constActual = actual;
      for (auto i = Zero<ASizeT>(); i < v_ui8_32::SIZE; ++i) {
        const auto expected = static_cast<UInt_8>(givenLane(i));
        Assert::IsTrue(expected == constActual[i], L"read by ASizeT", LINE_INFO());
        Assert::IsTrue(expected == constActual[static_cast<int>(i)], L"read by int", LINE_INFO());
      }
      actual[ASizeT{1}] = v_ui8_32::ValueType{42};
      actual[31] = v_ui8_32::ValueType{43};
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? 42 : i == 31 ? 43 : givenLane(i);
          },
          actual, L"write by index", LINE_INFO()
      );
    }

    TEST_METHOD(stores) {
      const auto given = givenLanes();
      v_ui8_32 vector;
      store(given, &vector);
      assertLanes(givenLane, vector, L"store to a vector", LINE_INFO());
      v_ui8_32::PackedType packed;
      store(given, &packed);
      assertLanes(givenLane, v_ui8_32(packed), L"store to a packed type", LINE_INFO());
      alignas(YMM_ALIGNMENT) std::array<UInt_8, 32> values{};
      store(given, values.data());
      for (auto i = Zero<ASizeT>(); i < v_ui8_32::SIZE; ++i) {
        Assert::IsTrue(static_cast<UInt_8>(givenLane(i)) == values[i], L"store to an array", LINE_INFO());
      }
    }
  };
}
