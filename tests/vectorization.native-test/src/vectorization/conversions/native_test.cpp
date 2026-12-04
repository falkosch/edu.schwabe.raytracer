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
  };
}
