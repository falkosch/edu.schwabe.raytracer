#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f32_3_SpecialValuesTest) {
  public:
    // Special value vector: {-0.0, NaN, inf}
    static v_f32_3 specialValues() {
      return v_f32_3(NegativeZero<Float_32>(), NotANumber<Float_32>(), Infinity<Float_32>());
    }

    static v_f32_3 normalValues() {
      return v_f32_3(1.0f, 2.0f, 3.0f);
    }

    static void assertSpecialValuesPreserved(const v_f32_3 &actual) {
      Assert::IsTrue(std::signbit(x(actual)), L"X: -0.0 sign bit lost", LINE_INFO());
      Assert::AreEqual(0.0f, x(actual), L"X: -0.0 value mismatch", LINE_INFO());
      Assert::IsTrue(std::isnan(y(actual)), L"Y: NaN not preserved", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), z(actual), L"Z: +inf not preserved", LINE_INFO());
    }

    // -- Construction, storage and access preserve special values --

    TEST_METHOD(constructionPreservesSpecialValues) {
      assertSpecialValuesPreserved(specialValues());
      const auto negativeInfinity = v_f32_3(NegativeInfinity<Float_32>());
      Assert::AreEqual(NegativeInfinity<Float_32>(), x(negativeInfinity));
      Assert::AreEqual(NegativeInfinity<Float_32>(), y(negativeInfinity));
      Assert::AreEqual(NegativeInfinity<Float_32>(), z(negativeInfinity));
    }

    TEST_METHOD(storeAndLoadPreserveSpecialValues) {
      std::array<Float_32, 3> values{};
      store(specialValues(), values.data());
      assertSpecialValuesPreserved(v_f32_3(values.data()));
    }

    TEST_METHOD(indexAccessPreservesSpecialValues) {
      const auto special = specialValues();
      Assert::IsTrue(std::signbit(special[VectorIndices::X]), L"-0.0 sign bit lost", LINE_INFO());
      Assert::IsTrue(std::isnan(special[VectorIndices::Y]), L"NaN not preserved", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), special[VectorIndices::Z], L"+inf not preserved", LINE_INFO());
    }

    TEST_METHOD(denormalsArePreserved) {
      const Float_32 denormal = std::numeric_limits<Float_32>::denorm_min();
      const v_f32_3 given{denormal, -denormal, denormal};
      std::array<Float_32, 3> values{};
      store(given, values.data());
      Assert::IsTrue(values[0] == denormal && values[1] == -denormal && values[2] == denormal);
    }

    // -- Blends, selects and swizzles preserve special values --

    TEST_METHOD(blendPreservesSpecialValues) {
      assertSpecialValuesPreserved(blend<true, true, true>(normalValues(), specialValues()));
      assertSpecialValuesPreserved(blend<false, false, false>(specialValues(), normalValues()));
      assertSpecialValuesPreserved(blendMasked(normalValues(), specialValues(), MaskAll<v_f32_3>()));
    }

    TEST_METHOD(selectPreservesSpecialValues) {
      assertSpecialValuesPreserved(select(true, specialValues(), normalValues()));
      assertSpecialValuesPreserved(select(MaskXYZ<v_f32_3>(), specialValues(), normalValues()));
      assertSpecialValuesPreserved(select(false, normalValues(), specialValues()));
    }

    TEST_METHOD(swizzlePreservesSpecialValues) {
      const auto rotated = yzx(specialValues());
      Assert::IsTrue(std::isnan(x(rotated)), L"NaN not preserved", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), y(rotated), L"+inf not preserved", LINE_INFO());
      Assert::IsTrue(std::signbit(z(rotated)), L"-0.0 sign bit lost", LINE_INFO());
      assertSpecialValuesPreserved(zxy(rotated));
    }

    TEST_METHOD(replaceComponentPreservesTheOtherSpecialValues) {
      const auto actual = replaceY(replaceY(specialValues(), 5.0f), NotANumber<Float_32>());
      assertSpecialValuesPreserved(actual);
    }

    // -- Sign handling --

    TEST_METHOD(isNegativeSeesNegativeZero) {
      Assert::AreEqual(static_cast<Int_32>(VectorBits::X), isNegative(v_f32_3(-0.0f, 0.0f, 1.0f)));
    }

    TEST_METHOD(absClearsTheSignOfNegativeZeroAndInfinity) {
      const auto actual = abs(v_f32_3(-0.0f, NegativeInfinity<Float_32>(), -1.0f));
      Assert::IsFalse(std::signbit(x(actual)), L"-0.0 keeps its sign", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), y(actual), L"-inf not turned", LINE_INFO());
      Assert::AreEqual(1.0f, z(actual), L"abs(-1)", LINE_INFO());
    }

    TEST_METHOD(negationFlipsTheSignOfZeroAndInfinity) {
      const auto actual = -v_f32_3(0.0f, Infinity<Float_32>(), -1.0f);
      Assert::IsTrue(std::signbit(x(actual)), L"-(0.0) is not -0.0", LINE_INFO());
      Assert::AreEqual(NegativeInfinity<Float_32>(), y(actual), L"-(inf)", LINE_INFO());
      Assert::AreEqual(1.0f, z(actual), L"-(-1)", LINE_INFO());
    }

    // -- NaN detection --

    TEST_METHOD(isNaNDetectsOnlyNaN) {
      const auto mask = isNaN(specialValues());
      Assert::AreEqual(0, x(mask), L"-0.0 is not NaN", LINE_INFO());
      Assert::AreEqual(-1, y(mask), L"NaN not detected", LINE_INFO());
      Assert::AreEqual(0, z(mask), L"inf is not NaN", LINE_INFO());
    }

    // -- Arithmetic with infinity --

    TEST_METHOD(infinityPropagatesThroughArithmetic) {
      const auto given = opaque(v_f32_3{Infinity<Float_32>(), NegativeInfinity<Float_32>(), 1.0f});
      const auto sum = given + One<v_f32_3>();
      Assert::AreEqual(Infinity<Float_32>(), x(sum));
      Assert::AreEqual(NegativeInfinity<Float_32>(), y(sum));
      Assert::AreEqual(2.0f, z(sum));

      const auto product = given * v_f32_3(-2.0f);
      Assert::AreEqual(NegativeInfinity<Float_32>(), x(product));
      Assert::AreEqual(Infinity<Float_32>(), y(product));
      Assert::AreEqual(-2.0f, z(product));
    }

    TEST_METHOD(minAndMaxOrderInfinities) {
      const v_f32_3 given{Infinity<Float_32>(), NegativeInfinity<Float_32>(), 1.0f};
      Assert::AreEqual(NegativeInfinity<Float_32>(), min(given));
      Assert::AreEqual(Infinity<Float_32>(), max(given));
      Assert::AreEqual(VectorIndices::Y, argmin(given));
      Assert::AreEqual(VectorIndices::X, argmax(given));
    }

    TEST_METHOD(comparisonsOrderInfinities) {
      const v_f32_3 given{Infinity<Float_32>(), NegativeInfinity<Float_32>(), 1.0f};
      const auto greater = given > Zero<v_f32_3>();
      Assert::AreEqual(-1, x(greater));
      Assert::AreEqual(0, y(greater));
      Assert::AreEqual(-1, z(greater));
    }

    // -- The unspecified fourth lane --

    TEST_METHOD(specialValuesInTheFourthLaneStayOutOfHorizontalResults) {
      for (const Float_32 fourth :
           {NotANumber<Float_32>(), Infinity<Float_32>(), NegativeInfinity<Float_32>(), NegativeZero<Float_32>(),
            std::numeric_limits<Float_32>::denorm_min()}) {
        const v_f32_3 given{_mm_set_ps(fourth, 6.0f, 3.0f, 2.0f)};
        Assert::AreEqual(11.0f, horizontalSum(given), L"horizontalSum", LINE_INFO());
        Assert::AreEqual(49.0f, dot(given, given), L"dot", LINE_INFO());
        Assert::AreEqual(7.0f, length(given), L"length", LINE_INFO());
        Assert::AreEqual(2.0f, min(given), L"min", LINE_INFO());
        Assert::AreEqual(6.0f, max(given), L"max", LINE_INFO());
        Assert::AreEqual(VectorIndices::X, argmin(given), L"argmin", LINE_INFO());
        Assert::AreEqual(VectorIndices::Z, argmax(given), L"argmax", LINE_INFO());
        Assert::IsFalse(anyTrue(given), L"anyTrue", LINE_INFO());
        Assert::IsTrue(allFalse(given), L"allFalse", LINE_INFO());
        Assert::IsTrue(allTrue(-given), L"allTrue", LINE_INFO());
        Assert::IsFalse(anyFalse(-given), L"anyFalse", LINE_INFO());
        Assert::AreEqual(0, isNegative(given), L"isNegative", LINE_INFO());
        Assert::IsTrue(allTrue(given == v_f32_3(2.0f, 3.0f, 6.0f)), L"equality", LINE_INFO());

        const auto normalized = normalize(given);
        Assert::AreEqual(2.0f / 7.0f, x(normalized), 1e-6f, L"normalize X", LINE_INFO());
        Assert::AreEqual(3.0f / 7.0f, y(normalized), 1e-6f, L"normalize Y", LINE_INFO());
        Assert::AreEqual(6.0f / 7.0f, z(normalized), 1e-6f, L"normalize Z", LINE_INFO());
      }
    }
  };
}
