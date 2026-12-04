#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_8_ConversionsTest) {
  public:
    TEST_METHOD(narrowsEachLaneWithWrapAround) {
      forEachSample<v_i32_8>([](const v_i32_8 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return v[i];
            },
            convert<v_i16_8>(v), L"v_i16_8", LINE_INFO()
        );
      });
    }

    TEST_METHOD(convertsToFloats) {
      forEachSample<v_i32_8>([](const v_i32_8 &v) {
        const auto actual = convert<v_f32_8>(v);
        for (auto i = Zero<ASizeT>(); i < v_i32_8::SIZE; ++i) {
          Assert::AreEqual(static_cast<Float_32>(v[i]), actual[i], L"v_f32_8", LINE_INFO());
        }
      });
    }
  };
}
