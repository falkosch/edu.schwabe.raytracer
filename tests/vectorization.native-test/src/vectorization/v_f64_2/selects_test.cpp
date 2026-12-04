#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_2_SelectsTest) {
  public:
    TEST_METHOD(selectsByABool) {
      const auto onTrue = lanesOf<v_f64_2>([](const ASizeT i) {
        return i + 1;
      });
      const auto onFalse = -onTrue;
      assertLanes(
          [&](const ASizeT i) {
            return onTrue[i];
          },
          select(true, onTrue, onFalse), L"true", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return onFalse[i];
          },
          select(false, onTrue, onFalse), L"false", LINE_INFO()
      );
    }

    TEST_METHOD(selectsByAMask) {
      // a lane of the mask is false if it is 0, true otherwise: comparison masks and any other number
      const auto onTrue = lanesOf<v_f64_2>([](const ASizeT i) {
        return i + 1;
      });
      const auto onFalse = -onTrue;
      for (auto bits = 0; bits < 1 << 2; ++bits) {
        const auto isTrue = [&](const ASizeT i) {
          return (bits >> i & 1) != 0;
        };
        const auto expected = [&](const ASizeT i) {
          return isTrue(i) ? onTrue[i] : onFalse[i];
        };
        for (const auto truth : {-1, 1, 42}) {
          const auto integers = lanesOf<v_ui64_2>([&](const ASizeT i) {
            return isTrue(i) ? truth : 0;
          });
          const auto floats = lanesOf<v_f64_2>([&](const ASizeT i) {
            return isTrue(i) ? truth : 0;
          });
          assertLanes(expected, select(integers, onTrue, onFalse), L"integer mask", LINE_INFO());
          assertLanes(expected, select(floats, onTrue, onFalse), L"float mask", LINE_INFO());
        }
        // a float mask of comparison results is NaN where it is true
        const auto mask = lanesOf<v_ui64_2>([&](const ASizeT i) {
          return laneMask(isTrue(i));
        });
        assertLanes(
            expected, select(std::bit_cast<v_f64_2>(mask), onTrue, onFalse), L"comparison mask as floats", LINE_INFO()
        );
      }
    }
  };
}
