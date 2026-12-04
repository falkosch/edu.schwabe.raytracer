#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_ConstantsTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    // the sign bits of x and y: the lanes a mask selects
    static ASizeT selectedLanes(const v_f32_2 &mask) {
      return static_cast<ASizeT>(isNegative(mask));
    }

    // exactly, also infinities
    static void assertBroadcast(const Float_32 expected, const v_f32_2 &actual, const wchar_t *message) {
      Assert::AreEqual(expected, x(actual), message, LINE_INFO());
      Assert::AreEqual(expected, y(actual), message, LINE_INFO());
    }

    TEST_METHOD(providesTheMasksOfTwoComponents) {
      Assert::AreEqual(
          static_cast<ASizeT>(VectorBits::X | VectorBits::Y), selectedLanes(MaskAll<v_f32_2>()), L"MaskAll", LINE_INFO()
      );
      Assert::AreEqual(static_cast<ASizeT>(0), selectedLanes(MaskNone<v_f32_2>()), L"MaskNone", LINE_INFO());
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::X), selectedLanes(MaskX<v_f32_2>()), L"MaskX", LINE_INFO());
      Assert::AreEqual(
          static_cast<ASizeT>(VectorBits::X | VectorBits::Y), selectedLanes(MaskXY<v_f32_2>()), L"MaskXY", LINE_INFO()
      );
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::Y), selectedLanes(MaskY<v_f32_2>()), L"MaskY", LINE_INFO());
    }

    TEST_METHOD(providesTheScalarConstantsInBothComponents) {
      assertBroadcast(DegreeToRadian<Float_32>(), DegreeToRadian<v_f32_2>(), L"DegreeToRadian");
      assertBroadcast(Epsilon<Float_32>(), Epsilon<v_f32_2>(), L"Epsilon");
      assertBroadcast(Half<Float_32>(), Half<v_f32_2>(), L"Half");
      assertBroadcast(Infinity<Float_32>(), Infinity<v_f32_2>(), L"Infinity");
      assertBroadcast(NegativeInfinity<Float_32>(), NegativeInfinity<v_f32_2>(), L"NegativeInfinity");
      assertBroadcast(NegativeOne<Float_32>(), NegativeOne<v_f32_2>(), L"NegativeOne");
      assertBroadcast(NegativeTwo<Float_32>(), NegativeTwo<v_f32_2>(), L"NegativeTwo");
      assertBroadcast(One<Float_32>(), One<v_f32_2>(), L"One");
      assertBroadcast(OneHalf<Float_32>(), OneHalf<v_f32_2>(), L"OneHalf");
      assertBroadcast(Pi<Float_32>(), Pi<v_f32_2>(), L"Pi");
      assertBroadcast(RadianToDegree<Float_32>(), RadianToDegree<v_f32_2>(), L"RadianToDegree");
      assertBroadcast(RadianToUniform<Float_32>(), RadianToUniform<v_f32_2>(), L"RadianToUniform");
      assertBroadcast(ReciprocalPi<Float_32>(), ReciprocalPi<v_f32_2>(), L"ReciprocalPi");
      assertBroadcast(SelfOcclusionEpsilon<Float_32>(), SelfOcclusionEpsilon<v_f32_2>(), L"SelfOcclusionEpsilon");
      assertBroadcast(Sin45<Float_32>(), Sin45<v_f32_2>(), L"Sin45");
      assertBroadcast(Two<Float_32>(), Two<v_f32_2>(), L"Two");
      assertBroadcast(Zero<Float_32>(), Zero<v_f32_2>(), L"Zero");
    }

    TEST_METHOD(providesNegativeZeroNotANumberAndTheAxes) {
      const auto negativeZero = NegativeZero<v_f32_2>();
      Assert::IsTrue(std::signbit(x(negativeZero)) && std::signbit(y(negativeZero)), L"NegativeZero", LINE_INFO());
      Assert::IsTrue(
          std::isnan(x(NotANumber<v_f32_2>())) && std::isnan(y(NotANumber<v_f32_2>())), L"NotANumber", LINE_INFO()
      );
      assertComponents(1.0f, 0.0f, OneX<v_f32_2>(), 0.0f, L"OneX");
      assertComponents(0.0f, 1.0f, OneY<v_f32_2>(), 0.0f, L"OneY");
    }
  };
}
