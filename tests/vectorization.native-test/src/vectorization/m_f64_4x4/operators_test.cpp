#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_f64_4x4_OperatorsTest) {
  public:
    TEST_METHOD(multipliesMatrixByScalarOnTheRight) {
      const auto identity = Identity<m_f64_4x4>();
      const auto actual = identity * 2.0;

      Assert::IsTrue(allTrue(actual.row0 == v_f64_4{2.0, 0.0, 0.0, 0.0}), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == v_f64_4{0.0, 2.0, 0.0, 0.0}), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == v_f64_4{0.0, 0.0, 2.0, 0.0}), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == v_f64_4{0.0, 0.0, 0.0, 2.0}), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(multipliesMatrixByScalarOnTheLeft) {
      const auto identity = Identity<m_f64_4x4>();
      const auto actual = 3.0 * identity;

      Assert::IsTrue(allTrue(actual.row0 == v_f64_4{3.0, 0.0, 0.0, 0.0}), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == v_f64_4{0.0, 3.0, 0.0, 0.0}), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == v_f64_4{0.0, 0.0, 3.0, 0.0}), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == v_f64_4{0.0, 0.0, 0.0, 3.0}), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(addsMatricesComponentWise) {
      const m_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const m_f64_4x4 b{
          v_f64_4{16.0, 15.0, 14.0, 13.0}, v_f64_4{12.0, 11.0, 10.0, 9.0}, v_f64_4{8.0, 7.0, 6.0, 5.0},
          v_f64_4{4.0, 3.0, 2.0, 1.0}
      };

      const auto actual = a + b;

      const v_f64_4 expectedRow{17.0, 17.0, 17.0, 17.0};
      Assert::IsTrue(allTrue(actual.row0 == expectedRow), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == expectedRow), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == expectedRow), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == expectedRow), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(matrixTimesIdentityReturnsSameMatrix) {
      const m_f64_4x4 given{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const auto identity = Identity<m_f64_4x4>();

      const auto actual = given * identity;

      Assert::IsTrue(allTrue(actual.row0 == given.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == given.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == given.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == given.row3), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(identityTimesMatrixReturnsSameMatrix) {
      const m_f64_4x4 given{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const auto identity = Identity<m_f64_4x4>();

      const auto actual = identity * given;

      Assert::IsTrue(allTrue(actual.row0 == given.row0), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == given.row1), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == given.row2), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == given.row3), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(multipliesTwoDiagonalMatrices) {
      const auto diag2 = Identity<m_f64_4x4>() * 2.0;
      const auto diag3 = Identity<m_f64_4x4>() * 3.0;

      const auto actual = diag2 * diag3;

      Assert::IsTrue(allTrue(actual.row0 == v_f64_4{6.0, 0.0, 0.0, 0.0}), L"row0 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row1 == v_f64_4{0.0, 6.0, 0.0, 0.0}), L"row1 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row2 == v_f64_4{0.0, 0.0, 6.0, 0.0}), L"row2 mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.row3 == v_f64_4{0.0, 0.0, 0.0, 6.0}), L"row3 mismatch", LINE_INFO());
    }

    TEST_METHOD(transformsVectorByIdentityMatrix) {
      const auto identity = Identity<m_f64_4x4>();
      const v_f64_4 v{1.0, 2.0, 3.0, 1.0};

      const auto actual = identity * v;

      Assert::IsTrue(allTrue(actual == v), L"identity transform mismatch", LINE_INFO());
    }

    TEST_METHOD(transformsVectorByDiagonalScalingMatrix) {
      const m_f64_4x4 scaling{
          v_f64_4{2.0, 0.0, 0.0, 0.0}, v_f64_4{0.0, 3.0, 0.0, 0.0}, v_f64_4{0.0, 0.0, 4.0, 0.0},
          v_f64_4{0.0, 0.0, 0.0, 1.0}
      };
      const v_f64_4 v{1.0, 1.0, 1.0, 1.0};

      const auto actual = scaling * v;

      Assert::IsTrue(allTrue(actual == v_f64_4{2.0, 3.0, 4.0, 1.0}), L"diagonal scale mismatch", LINE_INFO());
    }

    TEST_METHOD(vectorTimesIdentityMatrixReturnsSameVector) {
      const auto identity = Identity<m_f64_4x4>();
      const v_f64_4 v{5.0, 6.0, 7.0, 1.0};

      const auto actual = v * identity;

      Assert::IsTrue(allTrue(actual == v), L"identity transform mismatch", LINE_INFO());
    }

    TEST_METHOD(vectorTimesDiagonalScalingMatrixScalesEachComponent) {
      const m_f64_4x4 scaling{
          v_f64_4{2.0, 0.0, 0.0, 0.0}, v_f64_4{0.0, 3.0, 0.0, 0.0}, v_f64_4{0.0, 0.0, 4.0, 0.0},
          v_f64_4{0.0, 0.0, 0.0, 1.0}
      };
      const v_f64_4 v{1.0, 1.0, 1.0, 1.0};

      const auto actual = v * scaling;

      Assert::IsTrue(allTrue(actual == v_f64_4{2.0, 3.0, 4.0, 1.0}), L"vector-matrix mismatch", LINE_INFO());
    }
  };
}
