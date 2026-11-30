#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_ConstantsTest) {
  public:
    static void assertBroadcast(const v_f32_3::ValueType expected, const v_f32_3 &actual) {
      Assert::AreEqual(expected, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expected, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expected, z(actual), L"Z mismatch", LINE_INFO());
    }

    static void assertComponents(
        const v_f32_3::ValueType expectedX, const v_f32_3::ValueType expectedY, const v_f32_3::ValueType expectedZ,
        const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    // the sign bits of x, y and z: the lanes a mask selects
    static ASizeT selectedLanes(const v_f32_3 &mask) {
      return static_cast<ASizeT>(isNegative(mask));
    }

    TEST_METHOD(providesMaskAll) {
      Assert::AreEqual(
          static_cast<ASizeT>(VectorBits::X | VectorBits::Y | VectorBits::Z), selectedLanes(MaskAll<v_f32_3>())
      );
    }

    TEST_METHOD(providesMaskNone) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::None), selectedLanes(MaskNone<v_f32_3>()));
    }

    TEST_METHOD(providesMaskX) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::X), selectedLanes(MaskX<v_f32_3>()));
    }

    TEST_METHOD(providesMaskXY) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::X | VectorBits::Y), selectedLanes(MaskXY<v_f32_3>()));
    }

    TEST_METHOD(providesMaskXYZ) {
      Assert::AreEqual(
          static_cast<ASizeT>(VectorBits::X | VectorBits::Y | VectorBits::Z), selectedLanes(MaskXYZ<v_f32_3>())
      );
    }

    TEST_METHOD(providesMaskY) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::Y), selectedLanes(MaskY<v_f32_3>()));
    }

    TEST_METHOD(providesMaskYZ) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::Y | VectorBits::Z), selectedLanes(MaskYZ<v_f32_3>()));
    }

    TEST_METHOD(providesMaskZ) {
      Assert::AreEqual(static_cast<ASizeT>(VectorBits::Z), selectedLanes(MaskZ<v_f32_3>()));
    }

    TEST_METHOD(providesDegreeToRadian) {
      assertBroadcast(DegreeToRadian<v_f32_3::ValueType>(), DegreeToRadian<v_f32_3>());
    }

    TEST_METHOD(providesEpsilon) {
      assertBroadcast(Epsilon<v_f32_3::ValueType>(), Epsilon<v_f32_3>());
    }

    TEST_METHOD(providesHalf) {
      assertBroadcast(Half<v_f32_3::ValueType>(), Half<v_f32_3>());
    }

    TEST_METHOD(providesInfinity) {
      assertBroadcast(Infinity<v_f32_3::ValueType>(), Infinity<v_f32_3>());
    }

    TEST_METHOD(providesNegativeInfinity) {
      assertBroadcast(NegativeInfinity<v_f32_3::ValueType>(), NegativeInfinity<v_f32_3>());
    }

    TEST_METHOD(providesNegativeOne) {
      assertBroadcast(NegativeOne<v_f32_3::ValueType>(), NegativeOne<v_f32_3>());
    }

    TEST_METHOD(providesNegativeTwo) {
      assertBroadcast(NegativeTwo<v_f32_3::ValueType>(), NegativeTwo<v_f32_3>());
    }

    TEST_METHOD(providesOne) {
      assertBroadcast(One<v_f32_3::ValueType>(), One<v_f32_3>());
    }

    TEST_METHOD(providesOneHalf) {
      assertBroadcast(OneHalf<v_f32_3::ValueType>(), OneHalf<v_f32_3>());
    }

    TEST_METHOD(providesPi) {
      assertBroadcast(Pi<v_f32_3::ValueType>(), Pi<v_f32_3>());
    }

    TEST_METHOD(providesRadianToDegree) {
      assertBroadcast(RadianToDegree<v_f32_3::ValueType>(), RadianToDegree<v_f32_3>());
    }

    TEST_METHOD(providesRadianToUniform) {
      assertBroadcast(RadianToUniform<v_f32_3::ValueType>(), RadianToUniform<v_f32_3>());
    }

    TEST_METHOD(providesReciprocalPi) {
      assertBroadcast(ReciprocalPi<v_f32_3::ValueType>(), ReciprocalPi<v_f32_3>());
    }

    TEST_METHOD(providesSelfOcclusionEpsilon) {
      assertBroadcast(SelfOcclusionEpsilon<v_f32_3::ValueType>(), SelfOcclusionEpsilon<v_f32_3>());
    }

    TEST_METHOD(providesSin45) {
      assertBroadcast(Sin45<v_f32_3::ValueType>(), Sin45<v_f32_3>());
    }

    TEST_METHOD(providesTwo) {
      assertBroadcast(Two<v_f32_3::ValueType>(), Two<v_f32_3>());
    }

    TEST_METHOD(providesZero) {
      assertBroadcast(Zero<v_f32_3::ValueType>(), Zero<v_f32_3>());
    }

    TEST_METHOD(providesNegativeZero) {
      const auto actual = NegativeZero<v_f32_3>();
      assertBroadcast(0.0f, actual);
      Assert::IsTrue(allTrue(actual), L"every component has its sign bit set", LINE_INFO());
    }

    TEST_METHOD(providesNotANumber) {
      const auto actual = NotANumber<v_f32_3>();
      Assert::IsTrue(std::isnan(x(actual)), L"X is not NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(y(actual)), L"Y is not NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(z(actual)), L"Z is not NaN", LINE_INFO());
    }

    TEST_METHOD(providesOneX) {
      assertComponents(1.0f, 0.0f, 0.0f, OneX<v_f32_3>());
    }

    TEST_METHOD(providesOneY) {
      assertComponents(0.0f, 1.0f, 0.0f, OneY<v_f32_3>());
    }

    TEST_METHOD(providesOneZ) {
      assertComponents(0.0f, 0.0f, 1.0f, OneZ<v_f32_3>());
    }
  };
}
