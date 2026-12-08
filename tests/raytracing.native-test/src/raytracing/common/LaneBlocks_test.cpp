#include "raytracing_tests.h"

#include <raytracing/common/LaneBlocks.h>

namespace raytracer::test {
  TEST_CLASS(LaneBlocksTest) {
  public:
    TEST_METHOD(itsValuesAreZeroUntilTheyAreWritten) {
      const LaneBlocks<24> values;
      for (ASizeT first = 0; first < values.SIZE; first += Float8::SIZE) {
        Assert::IsTrue(allTrue(values.block(first) == Zero<Float8>()), L"a block of zeros", LINE_INFO());
      }
    }

    TEST_METHOD(oneValueIsALaneOfItsBlock) {
      // written one by one, read 8 at a time
      LaneBlocks<24> values;
      for (ASizeT index = 0; index < values.SIZE; ++index) {
        values[index] = static_cast<Float>(index) + Half<Float>();
      }
      for (ASizeT first = 0; first < values.SIZE; first += Float8::SIZE) {
        const auto block = std::as_const(values).block(first);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(static_cast<Float>(first + lane) + Half<Float>(), block[lane], L"its lane", LINE_INFO());
        }
      }
      // written 8 at a time, read one by one: the other blocks stay
      values.block(8) = Float8(static_cast<Float>(-3));
      for (ASizeT index = 0; index < values.SIZE; ++index) {
        const auto expected =
            index >= 8 && index < 16 ? static_cast<Float>(-3) : static_cast<Float>(index) + Half<Float>();
        Assert::AreEqual(expected, std::as_const(values)[index], L"its value", LINE_INFO());
      }
    }

    TEST_METHOD(itsDataAreTheValuesOneAfterTheOther) {
      // across the blocks, as a gather by the values' indices reads them
      LaneBlocks<24> values;
      for (ASizeT index = 0; index < values.SIZE; ++index) {
        values[index] = static_cast<Float>(index) + Half<Float>();
      }
      const auto* const data = values.data();
      for (ASizeT index = 0; index < values.SIZE; ++index) {
        Assert::AreEqual(static_cast<Float>(index) + Half<Float>(), data[index], L"its value", LINE_INFO());
      }
      const auto gathered = gather(data, Int8(23, 0, 7, 8, 15, 16, 9, 1));
      const auto expected = Float8(23, 0, 7, 8, 15, 16, 9, 1) + Half<Float8>();
      Assert::IsTrue(allTrue(gathered == expected), L"gathered across the blocks", LINE_INFO());
    }

    TEST_METHOD(uninitializedBlocksTakeWhatIsWritten) {
      // their lanes hold anything before: only what is written is read
      LaneBlocks<16> values{Uninitialized{}};
      values.block(0) = Float8(One<Float>());
      values.block(8) = Float8(Two<Float>());
      values[ASizeT{9}] = Half<Float>();
      Assert::IsTrue(allTrue(values.block(0) == Float8(One<Float>())), L"the first block", LINE_INFO());
      Assert::AreEqual(Two<Float>(), values[ASizeT{8}], L"the second block", LINE_INFO());
      Assert::AreEqual(Half<Float>(), values[ASizeT{9}], L"one value of it", LINE_INFO());
      Assert::AreEqual(Two<Float>(), values[ASizeT{15}], L"its last", LINE_INFO());
    }

    TEST_METHOD(aCopyHasItsOwnValues) {
      LaneBlocks<8> values;
      values[ASizeT{2}] = One<Float>();
      auto copy = values;
      copy[ASizeT{2}] = Two<Float>();
      Assert::AreEqual(One<Float>(), values[ASizeT{2}], L"the original", LINE_INFO());
      Assert::AreEqual(Two<Float>(), copy[ASizeT{2}], L"the copy", LINE_INFO());
    }
  };
}
