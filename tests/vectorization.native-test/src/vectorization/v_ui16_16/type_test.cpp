#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_16_TypeTest) {
  public:
    // distinct values, large in the odd lanes
    static v_ui16_16 givenLanes() {
      return lanesOf<v_ui16_16>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<UInt_16>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(VectorSizes::X16, v_ui16_16::SIZE, L"Size mismatch", LINE_INFO());
      Assert::AreEqual(
          sizeof(v_ui16_16::ValueType) * v_ui16_16::SIZE, sizeof(v_ui16_16), L"Memory size mismatch", LINE_INFO()
      );
      Assert::IsTrue(std::is_same_v<UInt_16, v_ui16_16::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<UInt_16, v_ui16_16::BoolType>, L"Bool type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui16_16, v_ui16_16::VectorType>, L"Vector type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui16_16, v_ui16_16::VectorBoolType>, L"Vector bool type mismatch", LINE_INFO());
      Assert::AreEqual(VectorSizes::X8, v_ui16_16::HALF_SIZE, L"Half size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_ui16_8, v_ui16_16::HalfVectorType>, L"Half vector type mismatch", LINE_INFO());
    }

    TEST_METHOD(apiAliasMatchesType) {
      Assert::IsTrue(std::is_same_v<UInt16_16, v_ui16_16>, L"UInt16_16 alias", LINE_INFO());
    }

    TEST_METHOD(constructsZero) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          v_ui16_16(), L"default constructor", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromAllLanes) {
      const v_ui16_16 actual(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16);
      assertLanes(
          [](const ASizeT i) {
            return i + 1;
          },
          actual, L"constructor by lanes", LINE_INFO()
      );
    }

    TEST_METHOD(constructsBroadcastFromValueType) {
      const v_ui16_16 actual(v_ui16_16::ValueType{60000});
      assertLanes(
          [](ASizeT) {
            return 60000;
          },
          actual, L"broadcast", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromValueTypePtr) {
      alignas(YMM_ALIGNMENT) const std::array<UInt_16, 16> given{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
      assertLanes(
          [&](const ASizeT i) {
            return given[i];
          },
          v_ui16_16(given.data()), L"constructor by pointer", LINE_INFO()
      );
    }

    TEST_METHOD(constructsAndAssignsPackedType) {
      const auto given = givenLanes();
      const v_ui16_16 constructed(given.components);
      assertLanes(givenLane, constructed, L"constructed from the packed type", LINE_INFO());
      v_ui16_16 assigned;
      assigned = given.components;
      assertLanes(givenLane, assigned, L"assigned from the packed type", LINE_INFO());
    }

    TEST_METHOD(constructsFromHalves) {
      const auto lower = lanesOf<v_ui16_8>([](const ASizeT i) {
        return i + 1;
      });
      const auto upper = lanesOf<v_ui16_8>([](const ASizeT i) {
        return i + 101;
      });
      assertLanes(
          [](const ASizeT i) {
            return i < v_ui16_16::HALF_SIZE ? i + 1 : i - v_ui16_16::HALF_SIZE + 101;
          },
          v_ui16_16(lower, upper), L"lower and upper half", LINE_INFO()
      );
    }

    TEST_METHOD(constructsBroadcastFromHalf) {
      const auto half = lanesOf<v_ui16_8>([](const ASizeT i) {
        return i + 1;
      });
      const auto expected = [](const ASizeT i) {
        return i % v_ui16_16::HALF_SIZE + 1;
      };
      assertLanes(expected, v_ui16_16(half), L"broadcast half vector", LINE_INFO());
      assertLanes(expected, v_ui16_16(half.components), L"broadcast packed half", LINE_INFO());
    }

    TEST_METHOD(readsAndWritesByIndex) {
      auto actual = givenLanes();
      const auto &constActual = actual;
      for (auto i = Zero<ASizeT>(); i < v_ui16_16::SIZE; ++i) {
        const auto expected = static_cast<UInt_16>(givenLane(i));
        Assert::IsTrue(expected == constActual[i], L"read by ASizeT", LINE_INFO());
        Assert::IsTrue(expected == constActual[static_cast<int>(i)], L"read by int", LINE_INFO());
      }
      actual[ASizeT{1}] = v_ui16_16::ValueType{42};
      actual[15] = v_ui16_16::ValueType{43};
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? 42 : i == 15 ? 43 : givenLane(i);
          },
          actual, L"write by index", LINE_INFO()
      );
    }

    TEST_METHOD(stores) {
      const auto given = givenLanes();
      v_ui16_16 vector;
      store(given, &vector);
      assertLanes(givenLane, vector, L"store to a vector", LINE_INFO());
      v_ui16_16::PackedType packed;
      store(given, &packed);
      assertLanes(givenLane, v_ui16_16(packed), L"store to a packed type", LINE_INFO());
      alignas(YMM_ALIGNMENT) std::array<UInt_16, 16> values{};
      store(given, values.data());
      for (auto i = Zero<ASizeT>(); i < v_ui16_16::SIZE; ++i) {
        Assert::IsTrue(static_cast<UInt_16>(givenLane(i)) == values[i], L"store to an array", LINE_INFO());
      }
    }
  };
}
