#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_f64_4x4_FunctionsTest) {
  public:
    TEST_METHOD(transposesFullMatrix) {
      const m_f64_4x4 given{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = transpose(given);

      Assert::IsTrue(allTrue(actual.row0 == v_f64_4{1.0, 5.0, 9.0, 13.0}), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == v_f64_4{2.0, 6.0, 10.0, 14.0}), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == v_f64_4{3.0, 7.0, 11.0, 15.0}), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == v_f64_4{4.0, 8.0, 12.0, 16.0}), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(transposeOfTransposeReturnsOriginal) {
      const m_f64_4x4 given{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = transpose(transpose(given));

      Assert::IsTrue(allTrue(actual.row0 == given.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == given.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == given.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == given.row3), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(inverseOfIdentityIsIdentity) {
      const auto identity = Identity<m_f64_4x4>();
      const auto actual = inverse(identity);

      Assert::IsTrue(allTrue(actual.row0 == identity.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == identity.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == identity.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == identity.row3), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(inverseOfScaleMatrixTimesOriginalReturnsIdentity) {
      const auto scaled = scale(Identity<m_f64_4x4>(), v_f64_4{2.0, 4.0, 5.0, 1.0});
      const auto inv = inverse(scaled);
      const auto actual = scaled * inv;

      const auto identity = Identity<m_f64_4x4>();
      Assert::IsTrue(allTrue(actual.row0 == identity.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == identity.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == identity.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == identity.row3), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(translateMovesPointByTranslationVector) {
      const auto matrix = translate(Identity<m_f64_4x4>(), v_f64_4{10.0, 20.0, 30.0, 0.0});
      const v_f64_4 point{0.0, 0.0, 0.0, 1.0};

      const auto actual = matrix * point;

      Assert::AreEqual(10.0, x(actual), L"translated x mismatch", LINE_INFO());
      Assert::AreEqual(20.0, y(actual), L"translated y mismatch", LINE_INFO());
      Assert::AreEqual(30.0, z(actual), L"translated z mismatch", LINE_INFO());
    }

    static void assertSameMatrix(const m_f64_4x4 &expected, const m_f64_4x4 &actual) {
      Assert::IsTrue(allTrue(expected.row0 == actual.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(expected.row1 == actual.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(expected.row2 == actual.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(expected.row3 == actual.row3), L"row3 mismatch", LINE_INFO());
    }

    // a matrix that is neither the identity nor symmetric
    static m_f64_4x4 givenTransformation() {
      return rotate(translate(Identity<m_f64_4x4>(), v_f64_4{1.0, -2.0, 3.0, 0.0}), 30.0, v_f64_4{1.0, 2.0, 3.0, 0.0});
    }

    TEST_METHOD(translateByThreeComponentsMatchesFourComponents) {
      const auto expected = translate(givenTransformation(), v_f64_4{2.0, 3.0, 4.0, 0.0});
      assertSameMatrix(expected, translate(givenTransformation(), v_f64_3{2.0, 3.0, 4.0}));
      // the fourth lane of the register doesn't count
      const v_f64_3 withNaN{v_f64_4(2.0, 3.0, 4.0, NotANumber<Float_64>()).components};
      assertSameMatrix(expected, translate(givenTransformation(), withNaN));
    }

    TEST_METHOD(scaleByThreeComponentsMatchesFourComponents) {
      const auto expected = scale(givenTransformation(), v_f64_4{2.0, 3.0, 4.0, 0.0});
      assertSameMatrix(expected, scale(givenTransformation(), v_f64_3{2.0, 3.0, 4.0}));
      const v_f64_3 withNaN{v_f64_4(2.0, 3.0, 4.0, NotANumber<Float_64>()).components};
      assertSameMatrix(expected, scale(givenTransformation(), withNaN));
    }

    TEST_METHOD(rotateAroundThreeComponentAxisMatchesFourComponents) {
      const auto expected = rotate(givenTransformation(), 50.0, v_f64_4{2.0, 3.0, 4.0, 0.0});
      assertSameMatrix(expected, rotate(givenTransformation(), 50.0, v_f64_3{2.0, 3.0, 4.0}));
      const v_f64_3 withNaN{v_f64_4(2.0, 3.0, 4.0, NotANumber<Float_64>()).components};
      assertSameMatrix(expected, rotate(givenTransformation(), 50.0, withNaN));
    }

    TEST_METHOD(scaleMultipliesDiagonalComponents) {
      const auto actual = scale(Identity<m_f64_4x4>(), v_f64_4{2.0, 3.0, 4.0, 1.0});

      Assert::AreEqual(2.0, x(actual.row0), L"scale x mismatch", LINE_INFO());
      Assert::AreEqual(3.0, y(actual.row1), L"scale y mismatch", LINE_INFO());
      Assert::AreEqual(4.0, z(actual.row2), L"scale z mismatch", LINE_INFO());
      Assert::AreEqual(1.0, w(actual.row3), L"scale w mismatch", LINE_INFO());
    }

    TEST_METHOD(rotateByNinetyDegreesAroundZAxisMapsXAxisToYAxis) {
      const auto rotated = rotate(Identity<m_f64_4x4>(), 90.0, v_f64_4{0.0, 0.0, 1.0, 0.0});
      const v_f64_4 xAxis{1.0, 0.0, 0.0, 1.0};

      const auto actual = rotated * xAxis;

      Assert::AreEqual(0.0, x(actual), 0.001, L"X should be ~0", LINE_INFO());
      Assert::AreEqual(1.0, y(actual), 0.001, L"Y should be ~1", LINE_INFO());
      Assert::AreEqual(0.0, z(actual), 0.001, L"Z should be 0", LINE_INFO());
    }

    TEST_METHOD(rotateByQuarterTurnsIsExact) {
      // exact zeros and ones at every multiple of 90 degrees, also negative and beyond a full turn: rotated into a
      // floor, a plane's normal must not tilt (cos 90 degrees in radians rounds to -4.4e-8)
      const v_f64_4 zAxis{0.0, 0.0, 1.0, 0.0};
      const struct {
        double angle;
        double y;
        double z;
      } quarterTurns[] = {{-90.0, 1.0, 0.0},   {90.0, -1.0, 0.0},  {180.0, 0.0, -1.0}, {270.0, 1.0, 0.0},
                          {-180.0, 0.0, -1.0}, {450.0, -1.0, 0.0}, {0.0, 0.0, 1.0}};
      for (const auto &turn : quarterTurns) {
        const auto actual = rotate(Identity<m_f64_4x4>(), turn.angle, v_f64_4{1.0, 0.0, 0.0, 0.0}) * zAxis;
        Assert::AreEqual(0.0, x(actual), L"x", LINE_INFO());
        Assert::AreEqual(turn.y, y(actual), L"y", LINE_INFO());
        Assert::AreEqual(turn.z, z(actual), L"z", LINE_INFO());
      }
    }

    TEST_METHOD(rotateBetweenQuarterTurnsKeepsTheAngle) {
      // 30 and 120 degrees around x: the remainder after the quarter turns rotates as before
      for (const auto angle : {30.0, 120.0, -150.0, 44.0, 46.0}) {
        const auto actual =
            rotate(Identity<m_f64_4x4>(), angle, v_f64_4{1.0, 0.0, 0.0, 0.0}) * v_f64_4{0.0, 1.0, 0.0, 0.0};
        const auto radian = angle * 3.14159265358979 / 180.0;
        Assert::AreEqual(std::cos(radian), y(actual), 1e-6, L"y", LINE_INFO());
        Assert::AreEqual(std::sin(radian), z(actual), 1e-6, L"z", LINE_INFO());
      }
    }

    TEST_METHOD(rotateByThreeSixtyDegreesApproximatesIdentity) {
      const auto rotated = rotate(Identity<m_f64_4x4>(), 360.0, v_f64_4{0.0, 0.0, 1.0, 0.0});
      const v_f64_4 xAxis{1.0, 0.0, 0.0, 1.0};

      const auto actual = rotated * xAxis;

      Assert::AreEqual(1.0, x(actual), 0.001, L"X should be ~1", LINE_INFO());
      Assert::AreEqual(0.0, y(actual), 0.001, L"Y should be ~0", LINE_INFO());
      Assert::AreEqual(0.0, z(actual), 0.001, L"Z should be 0", LINE_INFO());
    }

    TEST_METHOD(orthoProjectionOfSymmetricBoundsProducesUnitDiagonalOnRow0AndRow1) {
      const auto actual = ortho(-1.0, 1.0, 1.0, -1.0);

      Assert::AreEqual(1.0, x(actual.row0), 0.001, L"row0.x should be 1", LINE_INFO());
      Assert::AreEqual(0.0, y(actual.row0), L"row0.y should be 0", LINE_INFO());
      Assert::AreEqual(1.0, y(actual.row1), 0.001, L"row1.y should be 1", LINE_INFO());
      Assert::AreEqual(0.0, x(actual.row1), L"row1.x should be 0", LINE_INFO());
      Assert::AreEqual(-1.0, z(actual.row2), 0.001, L"row2.z should be -1", LINE_INFO());
    }

    TEST_METHOD(orthoProjectionOfAsymmetricBoundsScalesByReciprocalOfSpan) {
      // left=-2, right=2 -> span 4, 2/span = 0.5 on row0.x
      // top=3, bottom=-1 -> span 4, 2/span = 0.5 on row1.y
      const auto actual = ortho(-2.0, 2.0, 3.0, -1.0);

      Assert::AreEqual(0.5, x(actual.row0), 0.001, L"row0.x should be 0.5", LINE_INFO());
      Assert::AreEqual(0.5, y(actual.row1), 0.001, L"row1.y should be 0.5", LINE_INFO());
    }

    TEST_METHOD(perspectiveProjectionHasNonZeroFocalLengthAndMatchingRow3) {
      const auto actual = perspectiveFov(90.0, 800.0, 600.0, 0.1, 100.0);

      Assert::IsTrue(x(actual.row0) != 0.0, L"focal x should be non-zero", LINE_INFO());
      Assert::IsTrue(y(actual.row1) != 0.0, L"focal y should be non-zero", LINE_INFO());
      Assert::AreEqual(0.0, x(actual.row3), L"row3.x should be 0", LINE_INFO());
      Assert::AreEqual(1.0, z(actual.row3), L"row3.z should be 1", LINE_INFO());
      Assert::AreEqual(0.0, w(actual.row3), L"row3.w should be 0", LINE_INFO());
    }

    TEST_METHOD(unprojectReturnsFiniteCoordinatesForCenterOfScreen) {
      const auto identity = Identity<m_f64_4x4>();
      const v_f64_4 viewport{0.0, 0.0, 1.0 / 800.0, 1.0 / 600.0};
      const v_f64_4 screenPos{400.0, 300.0, 0.0, 0.0};

      const auto actual = unproject(screenPos, identity, viewport);

      Assert::IsFalse(std::isinf(x(actual)), L"x should be finite", LINE_INFO());
      Assert::IsFalse(std::isnan(x(actual)), L"x should not be NaN", LINE_INFO());
      Assert::IsFalse(std::isinf(y(actual)), L"y should be finite", LINE_INFO());
      Assert::IsFalse(std::isnan(y(actual)), L"y should not be NaN", LINE_INFO());
    }

    TEST_METHOD(translateAppendsTheTranslationToTheMatrix) {
      const v_f64_4 translation{2.0, 3.0, 4.0, 0.0};
      const auto given = givenTransformation();
      const auto expected = given * translate(Identity<m_f64_4x4>(), translation);
      const auto actual = translate(given, translation);
      for (auto row = Zero<ASizeT>(); row < v_f64_4::SIZE; ++row) {
        const v_f64_4 expectedRow = row == 0   ? expected.row0
                                    : row == 1 ? expected.row1
                                    : row == 2 ? expected.row2
                                               : expected.row3;
        const v_f64_4 actualRow = row == 0   ? actual.row0
                                  : row == 1 ? actual.row1
                                  : row == 2 ? actual.row2
                                             : actual.row3;
        for (auto i = Zero<ASizeT>(); i < v_f64_4::SIZE; ++i) {
          Assert::AreEqual(expectedRow[i], actualRow[i], 1e-6, L"the matrix times the translation", LINE_INFO());
        }
      }

      // two translations add up
      const auto twice =
          translate(translate(Identity<m_f64_4x4>(), v_f64_4{1.0, 2.0, 3.0, 0.0}), v_f64_4{10.0, 20.0, 30.0, 0.0});
      const auto moved = twice * OneW<v_f64_4>();
      Assert::IsTrue(
          allTrue(v_f64_4{11.0, 22.0, 33.0, 1.0} == moved), L"the origin after two translations", LINE_INFO()
      );
    }
  };
}
