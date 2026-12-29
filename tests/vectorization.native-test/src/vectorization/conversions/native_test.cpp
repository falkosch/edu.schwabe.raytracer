#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(NativeConversionsTest) {
  public:
    TEST_METHOD(narrowsSixtyFourBitIntegersByTheirLowerBits) {
      constexpr Int_64 Given = 0x123456789abcdef0;
      Assert::AreEqual(static_cast<Int_8>(0xf0), convert<Int_8>(Given), L"Int_8", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_8>(0xf0), convert<UInt_8>(Given), L"UInt_8", LINE_INFO());
      Assert::AreEqual(static_cast<Int_16>(0xdef0), convert<Int_16>(Given), L"Int_16", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_16>(0xdef0), convert<UInt_16>(Given), L"UInt_16", LINE_INFO());
      Assert::AreEqual(UInt_8{255}, convert<UInt_8>(Int_64{-1}), L"-1 as UInt_8", LINE_INFO());
      Assert::AreEqual(Int_16{-2}, convert<Int_16>(Int_64{-2}), L"-2 as Int_16", LINE_INFO());
    }

    TEST_METHOD(roundsToTheNearestIntegerOfEitherSignedness) {
      for (const auto &[value, expected] : {std::pair{2.7, 3}, {2.5, 2}, {3.5, 4}, {0.4, 0}}) {
        const auto single = opaque(static_cast<Float_32>(value));
        const auto twice = opaque(static_cast<Float_64>(value));
        Assert::AreEqual(expected, convert<Int_32>(single), L"Int_32 of Float_32", LINE_INFO());
        Assert::AreEqual(expected, convert<Int_32>(twice), L"Int_32 of Float_64", LINE_INFO());
        Assert::AreEqual(static_cast<UInt_32>(expected), convert<UInt_32>(single), L"UInt_32 of Float_32", LINE_INFO());
        Assert::AreEqual(static_cast<UInt_32>(expected), convert<UInt_32>(twice), L"UInt_32 of Float_64", LINE_INFO());
        Assert::IsTrue(static_cast<Int_64>(expected) == convert<Int_64>(single), L"Int_64 of Float_32", LINE_INFO());
        Assert::IsTrue(static_cast<Int_64>(expected) == convert<Int_64>(twice), L"Int_64 of Float_64", LINE_INFO());
        Assert::IsTrue(static_cast<UInt_64>(expected) == convert<UInt_64>(single), L"UInt_64 of Float_32", LINE_INFO());
        Assert::IsTrue(static_cast<UInt_64>(expected) == convert<UInt_64>(twice), L"UInt_64 of Float_64", LINE_INFO());
      }
    }

    TEST_METHOD(convertsToTheUpperHalfOfTheUnsignedRanges) {
      Assert::AreEqual(UInt_32{4000000000}, convert<UInt_32>(opaque(4e9f)), L"UInt_32 of Float_32", LINE_INFO());
      Assert::AreEqual(
          UInt_32{4294967295}, convert<UInt_32>(opaque(4294967295.0)), L"UInt_32 of Float_64", LINE_INFO()
      );
      const auto half = UInt_64{1} << 63;
      Assert::IsTrue(half == convert<UInt_64>(opaque(9223372036854775808.0f)), L"2^63 of Float_32", LINE_INFO());
      Assert::IsTrue(half == convert<UInt_64>(opaque(9223372036854775808.0)), L"2^63 of Float_64", LINE_INFO());
      Assert::IsTrue(
          half - 1024 == convert<UInt_64>(opaque(9223372036854774784.0)), L"the double before 2^63", LINE_INFO()
      );
      Assert::IsTrue(
          UInt_64{15000000000000000000u} == convert<UInt_64>(opaque(1.5e19)), L"1.5e19 of Float_64", LINE_INFO()
      );
      Assert::IsTrue(
          static_cast<UInt_64>(1.5e19f) == convert<UInt_64>(opaque(1.5e19f)), L"1.5e19 of Float_32", LINE_INFO()
      );
    }
  };
}
