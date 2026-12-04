#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_8_AccessorsTest) {
  public:
    // distinct values, large in the odd lanes
    static v_ui16_8 givenLanes() {
      return lanesOf<v_ui16_8>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<UInt_16>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(componentReadsItsLane) {
      const auto given = givenLanes();
      forEachIndex<v_ui16_8::SIZE>([&]<ASizeT Index>() {
        Assert::IsTrue(static_cast<UInt_16>(givenLane(Index)) == component<Index>(given), L"component", LINE_INFO());
      });
    }

    TEST_METHOD(namedAccessorsReadTheirLane) {
      const auto given = givenLanes();
      Assert::IsTrue(static_cast<UInt_16>(givenLane(0)) == x1(given), L"x1", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(1)) == x2(given), L"x2", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(2)) == x3(given), L"x3", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(3)) == x4(given), L"x4", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(4)) == x5(given), L"x5", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(5)) == x6(given), L"x6", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(6)) == x7(given), L"x7", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_16>(givenLane(7)) == x8(given), L"x8", LINE_INFO());
    }

    TEST_METHOD(replaceComponentReplacesOnlyItsLane) {
      const auto given = givenLanes();
      forEachIndex<v_ui16_8::SIZE>([&]<ASizeT Index>() {
        assertLanes(
            [](const ASizeT i) {
              return i == Index ? 60000 : givenLane(i);
            },
            replaceComponent<Index>(given, v_ui16_8::ValueType{60000}), L"replaceComponent", LINE_INFO()
        );
      });
    }

    TEST_METHOD(namedReplacementsReplaceOnlyTheirLane) {
      const auto given = givenLanes();
      const auto assertReplaced = [](const ASizeT index, const v_ui16_8 &actual) {
        assertLanes(
            [&](const ASizeT i) {
              return i == index ? 60000 : givenLane(i);
            },
            actual, L"replaceX...", LINE_INFO()
        );
      };
      assertReplaced(0, replaceX1(given, v_ui16_8::ValueType{60000}));
      assertReplaced(1, replaceX2(given, v_ui16_8::ValueType{60000}));
      assertReplaced(2, replaceX3(given, v_ui16_8::ValueType{60000}));
      assertReplaced(3, replaceX4(given, v_ui16_8::ValueType{60000}));
      assertReplaced(4, replaceX5(given, v_ui16_8::ValueType{60000}));
      assertReplaced(5, replaceX6(given, v_ui16_8::ValueType{60000}));
      assertReplaced(6, replaceX7(given, v_ui16_8::ValueType{60000}));
      assertReplaced(7, replaceX8(given, v_ui16_8::ValueType{60000}));
    }
  };
}
