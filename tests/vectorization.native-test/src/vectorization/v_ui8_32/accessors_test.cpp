#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui8_32_AccessorsTest) {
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

    TEST_METHOD(componentReadsItsLane) {
      const auto given = givenLanes();
      forEachIndex<v_ui8_32::SIZE>([&]<ASizeT Index>() {
        Assert::IsTrue(static_cast<UInt_8>(givenLane(Index)) == component<Index>(given), L"component", LINE_INFO());
      });
    }

    TEST_METHOD(namedAccessorsReadTheirLane) {
      const auto given = givenLanes();
      Assert::IsTrue(static_cast<UInt_8>(givenLane(0)) == x1(given), L"x1", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(1)) == x2(given), L"x2", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(2)) == x3(given), L"x3", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(3)) == x4(given), L"x4", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(4)) == x5(given), L"x5", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(5)) == x6(given), L"x6", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(6)) == x7(given), L"x7", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(7)) == x8(given), L"x8", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(8)) == x9(given), L"x9", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(9)) == x10(given), L"x10", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(10)) == x11(given), L"x11", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(11)) == x12(given), L"x12", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(12)) == x13(given), L"x13", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(13)) == x14(given), L"x14", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(14)) == x15(given), L"x15", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(15)) == x16(given), L"x16", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(16)) == x17(given), L"x17", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(17)) == x18(given), L"x18", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(18)) == x19(given), L"x19", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(19)) == x20(given), L"x20", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(20)) == x21(given), L"x21", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(21)) == x22(given), L"x22", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(22)) == x23(given), L"x23", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(23)) == x24(given), L"x24", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(24)) == x25(given), L"x25", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(25)) == x26(given), L"x26", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(26)) == x27(given), L"x27", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(27)) == x28(given), L"x28", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(28)) == x29(given), L"x29", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(29)) == x30(given), L"x30", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(30)) == x31(given), L"x31", LINE_INFO());
      Assert::IsTrue(static_cast<UInt_8>(givenLane(31)) == x32(given), L"x32", LINE_INFO());
    }

    TEST_METHOD(replaceComponentReplacesOnlyItsLane) {
      const auto given = givenLanes();
      forEachIndex<v_ui8_32::SIZE>([&]<ASizeT Index>() {
        assertLanes(
            [](const ASizeT i) {
              return i == Index ? 200 : givenLane(i);
            },
            replaceComponent<Index>(given, v_ui8_32::ValueType{200}), L"replaceComponent", LINE_INFO()
        );
      });
    }

    TEST_METHOD(namedReplacementsReplaceOnlyTheirLane) {
      const auto given = givenLanes();
      const auto assertReplaced = [](const ASizeT index, const v_ui8_32 &actual) {
        assertLanes(
            [&](const ASizeT i) {
              return i == index ? 200 : givenLane(i);
            },
            actual, L"replaceX...", LINE_INFO()
        );
      };
      assertReplaced(0, replaceX1(given, v_ui8_32::ValueType{200}));
      assertReplaced(1, replaceX2(given, v_ui8_32::ValueType{200}));
      assertReplaced(2, replaceX3(given, v_ui8_32::ValueType{200}));
      assertReplaced(3, replaceX4(given, v_ui8_32::ValueType{200}));
      assertReplaced(4, replaceX5(given, v_ui8_32::ValueType{200}));
      assertReplaced(5, replaceX6(given, v_ui8_32::ValueType{200}));
      assertReplaced(6, replaceX7(given, v_ui8_32::ValueType{200}));
      assertReplaced(7, replaceX8(given, v_ui8_32::ValueType{200}));
      assertReplaced(8, replaceX9(given, v_ui8_32::ValueType{200}));
      assertReplaced(9, replaceX10(given, v_ui8_32::ValueType{200}));
      assertReplaced(10, replaceX11(given, v_ui8_32::ValueType{200}));
      assertReplaced(11, replaceX12(given, v_ui8_32::ValueType{200}));
      assertReplaced(12, replaceX13(given, v_ui8_32::ValueType{200}));
      assertReplaced(13, replaceX14(given, v_ui8_32::ValueType{200}));
      assertReplaced(14, replaceX15(given, v_ui8_32::ValueType{200}));
      assertReplaced(15, replaceX16(given, v_ui8_32::ValueType{200}));
      assertReplaced(16, replaceX17(given, v_ui8_32::ValueType{200}));
      assertReplaced(17, replaceX18(given, v_ui8_32::ValueType{200}));
      assertReplaced(18, replaceX19(given, v_ui8_32::ValueType{200}));
      assertReplaced(19, replaceX20(given, v_ui8_32::ValueType{200}));
      assertReplaced(20, replaceX21(given, v_ui8_32::ValueType{200}));
      assertReplaced(21, replaceX22(given, v_ui8_32::ValueType{200}));
      assertReplaced(22, replaceX23(given, v_ui8_32::ValueType{200}));
      assertReplaced(23, replaceX24(given, v_ui8_32::ValueType{200}));
      assertReplaced(24, replaceX25(given, v_ui8_32::ValueType{200}));
      assertReplaced(25, replaceX26(given, v_ui8_32::ValueType{200}));
      assertReplaced(26, replaceX27(given, v_ui8_32::ValueType{200}));
      assertReplaced(27, replaceX28(given, v_ui8_32::ValueType{200}));
      assertReplaced(28, replaceX29(given, v_ui8_32::ValueType{200}));
      assertReplaced(29, replaceX30(given, v_ui8_32::ValueType{200}));
      assertReplaced(30, replaceX31(given, v_ui8_32::ValueType{200}));
      assertReplaced(31, replaceX32(given, v_ui8_32::ValueType{200}));
    }

    TEST_METHOD(readsHalves) {
      const auto given = givenLanes();
      assertLanes(givenLane, lowerHalf(given), L"lower half", LINE_INFO());
      assertLanes(
          [](const ASizeT i) {
            return givenLane(v_ui8_32::HALF_SIZE + i);
          },
          upperHalf(given), L"upper half", LINE_INFO()
      );
    }
  };
}
