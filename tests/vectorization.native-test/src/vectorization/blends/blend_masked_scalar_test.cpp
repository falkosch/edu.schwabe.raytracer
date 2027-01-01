#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(BlendMaskedScalarTest) {
  public:
    TEST_METHOD(variadicBlendsTwoBoolWithBoolMask) {
      constexpr auto givenOnBitNotSet = false;
      constexpr auto givenOnBitSet = true;

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, false);
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, true);
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoInt_8WithInt_8Mask) {
      constexpr auto givenOnBitNotSet = Int_8{15};
      constexpr auto givenOnBitSet = Int_8{122};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Int_8>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Int_8>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoUInt_8WithUInt_8Mask) {
      constexpr auto givenOnBitNotSet = UInt_8{15};
      constexpr auto givenOnBitSet = UInt_8{240};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<UInt_8>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<UInt_8>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoInt_16WithInt_16Mask) {
      constexpr auto givenOnBitNotSet = Int_16{15};
      constexpr auto givenOnBitSet = Int_16{122};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Int_16>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Int_16>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoUInt_16WithUInt_16Mask) {
      constexpr auto givenOnBitNotSet = UInt_16{15};
      constexpr auto givenOnBitSet = UInt_16{240};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<UInt_16>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<UInt_16>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoInt_32WithInt_32Mask) {
      constexpr auto givenOnBitNotSet = Int_32{15};
      constexpr auto givenOnBitSet = Int_32{122};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Int_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Int_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoUInt_32WithUInt_32Mask) {
      constexpr auto givenOnBitNotSet = UInt_32{15};
      constexpr auto givenOnBitSet = UInt_32{240};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<UInt_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<UInt_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoInt_64WithInt_64Mask) {
      constexpr auto givenOnBitNotSet = Int_64{15};
      constexpr auto givenOnBitSet = Int_64{122};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Int_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Int_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoUInt_64WithUInt_64Mask) {
      constexpr auto givenOnBitNotSet = UInt_64{15};
      constexpr auto givenOnBitSet = UInt_64{240};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<UInt_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<UInt_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    // by the mask's highest bit alone, as a lane of the vectors' blendMasked
    TEST_METHOD(integerMasksCountByTheirHighestBit) {
      Assert::AreEqual(Int_8{2}, blendMasked(Int_8{1}, Int_8{2}, opaque(Int_8{-128})), L"Int_8, set", LINE_INFO());
      Assert::AreEqual(Int_8{1}, blendMasked(Int_8{1}, Int_8{2}, opaque(Int_8{127})), L"Int_8, clear", LINE_INFO());
      Assert::AreEqual(UInt_8{2}, blendMasked(UInt_8{1}, UInt_8{2}, opaque(UInt_8{0x80})), L"UInt_8, set", LINE_INFO());
      Assert::AreEqual(UInt_8{1}, blendMasked(UInt_8{1}, UInt_8{2}, opaque(UInt_8{0x7f})), L"UInt_8, clear", LINE_INFO());
      Assert::IsTrue(Int_16{2} == blendMasked(Int_16{1}, Int_16{2}, opaque(Int_16{-32768})), L"Int_16, set", LINE_INFO());
      Assert::IsTrue(Int_16{1} == blendMasked(Int_16{1}, Int_16{2}, opaque(Int_16{32767})), L"Int_16, clear", LINE_INFO());
      Assert::IsTrue(
          UInt_16{2} == blendMasked(UInt_16{1}, UInt_16{2}, opaque(UInt_16{0x8000})), L"UInt_16, set", LINE_INFO()
      );
      Assert::IsTrue(
          UInt_16{1} == blendMasked(UInt_16{1}, UInt_16{2}, opaque(UInt_16{0x7fff})), L"UInt_16, clear", LINE_INFO()
      );
      Assert::IsTrue(
          Int_32{2} == blendMasked(Int_32{1}, Int_32{2}, opaque(std::numeric_limits<Int_32>::min())), L"Int_32, set",
          LINE_INFO()
      );
      Assert::IsTrue(Int_32{1} == blendMasked(Int_32{1}, Int_32{2}, opaque(Int_32{1})), L"Int_32, clear", LINE_INFO());
      Assert::IsTrue(
          UInt_32{2} == blendMasked(UInt_32{1}, UInt_32{2}, opaque(UInt_32{0x80000000u})), L"UInt_32, set", LINE_INFO()
      );
      Assert::IsTrue(
          UInt_32{1} == blendMasked(UInt_32{1}, UInt_32{2}, opaque(UInt_32{0x7fffffffu})), L"UInt_32, clear", LINE_INFO()
      );
      Assert::IsTrue(
          Int_64{2} == blendMasked(Int_64{1}, Int_64{2}, opaque(std::numeric_limits<Int_64>::min())), L"Int_64, set",
          LINE_INFO()
      );
      Assert::IsTrue(Int_64{1} == blendMasked(Int_64{1}, Int_64{2}, opaque(Int_64{1})), L"Int_64, clear", LINE_INFO());
      Assert::IsTrue(
          UInt_64{2} == blendMasked(UInt_64{1}, UInt_64{2}, opaque(UInt_64{1} << 63)), L"UInt_64, set", LINE_INFO()
      );
      Assert::IsTrue(
          UInt_64{1} == blendMasked(UInt_64{1}, UInt_64{2}, opaque(~(UInt_64{1} << 63))), L"UInt_64, clear", LINE_INFO()
      );
    }

    TEST_METHOD(variadicBlendsTwoFloat_32WithBool_32Mask) {
      constexpr auto givenOnBitNotSet = Float_32{1.0f};
      constexpr auto givenOnBitSet = Float_32{5.0f};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Bool_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Bool_32>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }

    TEST_METHOD(variadicBlendsTwoFloat_64WithBool_64Mask) {
      constexpr auto givenOnBitNotSet = Float_64{1.0f};
      constexpr auto givenOnBitSet = Float_64{5.0f};

      {
        constexpr auto expected = givenOnBitNotSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskNone<Bool_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }

      {
        constexpr auto expected = givenOnBitSet;
        const auto actual = blendMasked(givenOnBitNotSet, givenOnBitSet, MaskAll<Bool_64>());
        Assert::AreEqual(expected, actual, L"blend masked value mismatch", LINE_INFO());
      }
    }
  };
}
