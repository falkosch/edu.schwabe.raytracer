#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_AccessorsTest) {
  public:
    TEST_METHOD(takesTheHalvesApart) {
      const v_ui64_8 given(
          UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8}
      );
      assertLanes(
          [&](const ASizeT i) {
            return i + 1;
          },
          lowerHalf(given), L"lowerHalf", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i + 5;
          },
          upperHalf(given), L"upperHalf", LINE_INFO()
      );
    }

    TEST_METHOD(readsComponents) {
      const v_ui64_8 given(
          UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8}
      );
      forEachIndex<v_ui64_8::SIZE>([&]<ASizeT Index>() {
        Assert::AreEqual(static_cast<UInt_64>(Index + 1), component<Index>(given), L"component", LINE_INFO());
      });
      Assert::AreEqual(UInt_64{1}, x1(given), L"x1", LINE_INFO());
      Assert::AreEqual(UInt_64{2}, x2(given), L"x2", LINE_INFO());
      Assert::AreEqual(UInt_64{3}, x3(given), L"x3", LINE_INFO());
      Assert::AreEqual(UInt_64{4}, x4(given), L"x4", LINE_INFO());
      Assert::AreEqual(UInt_64{5}, x5(given), L"x5", LINE_INFO());
      Assert::AreEqual(UInt_64{6}, x6(given), L"x6", LINE_INFO());
      Assert::AreEqual(UInt_64{7}, x7(given), L"x7", LINE_INFO());
      Assert::AreEqual(UInt_64{8}, x8(given), L"x8", LINE_INFO());
    }

    TEST_METHOD(replacesComponents) {
      const v_ui64_8 given(
          UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8}
      );
      forEachIndex<v_ui64_8::SIZE>([&]<ASizeT Index>() {
        assertLanes(
            [&](const ASizeT i) {
              return i == Index ? UInt_64{99} : given[i];
            },
            replaceComponent<Index>(given, UInt_64{99}), L"replaceComponent", LINE_INFO()
        );
      });
      assertLanes(
          [&](const ASizeT i) {
            return i == 0 ? UInt_64{99} : given[i];
          },
          replaceX1(given, UInt_64{99}), L"replaceX1", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 1 ? UInt_64{99} : given[i];
          },
          replaceX2(given, UInt_64{99}), L"replaceX2", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 2 ? UInt_64{99} : given[i];
          },
          replaceX3(given, UInt_64{99}), L"replaceX3", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 3 ? UInt_64{99} : given[i];
          },
          replaceX4(given, UInt_64{99}), L"replaceX4", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 4 ? UInt_64{99} : given[i];
          },
          replaceX5(given, UInt_64{99}), L"replaceX5", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 5 ? UInt_64{99} : given[i];
          },
          replaceX6(given, UInt_64{99}), L"replaceX6", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 6 ? UInt_64{99} : given[i];
          },
          replaceX7(given, UInt_64{99}), L"replaceX7", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i == 7 ? UInt_64{99} : given[i];
          },
          replaceX8(given, UInt_64{99}), L"replaceX8", LINE_INFO()
      );
    }
  };
}
