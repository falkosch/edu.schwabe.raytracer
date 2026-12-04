#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(Blend128iTest) {
  public:
    TEST_METHOD(blends16BitLanes) {
      const auto a = lanesOf<v_i16_8>([](const ASizeT i) {
        return i + 1;
      });
      const auto b = lanesOf<v_i16_8>([](const ASizeT i) {
        return i + 65;
      });
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return false ? i + 65 : i + 1;
          },
          v_i16_8(blend16<false, false, false, false, false, false, false, false>(a.components, b.components)), L"none",
          LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return true ? i + 65 : i + 1;
          },
          v_i16_8(blend16<true, true, true, true, true, true, true, true>(a.components, b.components)), L"all",
          LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 2 == 1 ? i + 65 : i + 1;
          },
          v_i16_8(blend16<false, true, false, true, false, true, false, true>(a.components, b.components)),
          L"odd lanes", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return (i < 3 || i == 6) ? i + 65 : i + 1;
          },
          v_i16_8(blend16<true, true, true, false, false, false, true, false>(a.components, b.components)),
          L"some lanes", LINE_INFO()
      );
    }

    TEST_METHOD(blends8BitLanes) {
      const auto a = lanesOf<v_i8_16>([](const ASizeT i) {
        return i + 1;
      });
      const auto b = lanesOf<v_i8_16>([](const ASizeT i) {
        return i + 65;
      });
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return false ? i + 65 : i + 1;
          },
          v_i8_16(
              blend8<
                  false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, false>(a.components, b.components)
          ),
          L"none", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return true ? i + 65 : i + 1;
          },
          v_i8_16(
              blend8<true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true>(
                  a.components, b.components
              )
          ),
          L"all", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 2 == 1 ? i + 65 : i + 1;
          },
          v_i8_16(
              blend8<
                  false, true, false, true, false, true, false, true, false, true, false, true, false, true, false,
                  true>(a.components, b.components)
          ),
          L"odd lanes", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return (i < 3 || i == 14) ? i + 65 : i + 1;
          },
          v_i8_16(
              blend8<
                  true, true, true, false, false, false, false, false, false, false, false, false, false, false, true,
                  false>(a.components, b.components)
          ),
          L"some lanes", LINE_INFO()
      );
    }
  };
}
