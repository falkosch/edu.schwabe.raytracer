#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_8_ConversionsTest) {
  public:
    TEST_METHOD(convertsToFloatsInLaneOrder) {
      const v_ui32_8 given{0u, 1u, 2u, 3u, 0x00ffffffu, 1000u, 0x80000000u, 0xffffffffu};
      const auto actual = convert<v_f32_8>(given);
      Assert::IsTrue(std::is_same_v<const v_f32_8, decltype(actual)>, L"Result type mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, x1(actual), L"X1 mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, x2(actual), L"X2 mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, x3(actual), L"X3 mismatch", LINE_INFO());
      Assert::AreEqual(3.0f, x4(actual), L"X4 mismatch", LINE_INFO());
      Assert::AreEqual(16777215.0f, x5(actual), L"X5: 2^24 - 1 exactly", LINE_INFO());
      Assert::AreEqual(1000.0f, x6(actual), L"X6 mismatch", LINE_INFO());
      Assert::AreEqual(2147483648.0f, x7(actual), L"X7: the high bit as 2^31", LINE_INFO());
      Assert::AreEqual(4294967296.0f, x8(actual), L"X8: 2^32 - 1 rounds to 2^32", LINE_INFO());
    }

    TEST_METHOD(convertsEachHalfLikeTheFourLaneType) {
      const v_ui32_4 lower{7u, 0x7fffffffu, 0x80000001u, 0xc13fa9a9u};
      const v_ui32_4 upper{0x91e10da5u, 0xfffffffeu, 12345u, 0u};
      const auto actual = convert<v_f32_8>(v_ui32_8{x(lower), y(lower), z(lower), w(lower),
                                                    x(upper), y(upper), z(upper), w(upper)});
      const auto expected = v_f32_8(convert<v_f32_4>(lower), convert<v_f32_4>(upper));
      Assert::IsTrue(allTrue(expected == actual), L"lanes as convert<v_f32_4> of the halves", LINE_INFO());
    }

    TEST_METHOD(convertsABroadcastHalf) {
      const v_ui32_4 half{1u, 2u, 0xffffff00u, 0x00ffffffu};
      const auto actual = convert<v_f32_8>(v_ui32_8(half));
      const auto expected = v_f32_8(convert<v_f32_4>(half));
      Assert::IsTrue(allTrue(expected == actual), L"both halves converted", LINE_INFO());
    }

    TEST_METHOD(narrowsEachLaneWithWrapAround) {
      forEachSample<v_ui32_8>([](const v_ui32_8 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return v[i];
            },
            convert<v_ui16_8>(v), L"v_ui16_8", LINE_INFO()
        );
      });
    }
  };
}
