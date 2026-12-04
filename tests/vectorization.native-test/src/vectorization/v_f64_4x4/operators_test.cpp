#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x4_OperatorsTest) {
  public:
    TEST_METHOD(addsComponentWise) {
      const v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{
          v_f64_4{10.0, 20.0, 30.0, 40.0}, v_f64_4{50.0, 60.0, 70.0, 80.0}, v_f64_4{90.0, 100.0, 110.0, 120.0},
          v_f64_4{130.0, 140.0, 150.0, 160.0}
      };

      const auto actual = a + b;

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{11.0, 22.0, 33.0, 44.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{55.0, 66.0, 77.0, 88.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{99.0, 110.0, 121.0, 132.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{143.0, 154.0, 165.0, 176.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(subtractsComponentWise) {
      const v_f64_4x4 a{
          v_f64_4{10.0, 20.0, 30.0, 40.0}, v_f64_4{50.0, 60.0, 70.0, 80.0}, v_f64_4{90.0, 100.0, 110.0, 120.0},
          v_f64_4{130.0, 140.0, 150.0, 160.0}
      };
      const v_f64_4x4 b{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = a - b;

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{9.0, 18.0, 27.0, 36.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{45.0, 54.0, 63.0, 72.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{81.0, 90.0, 99.0, 108.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{117.0, 126.0, 135.0, 144.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(multipliesComponentWise) {
      const v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{
          v_f64_4{2.0, 3.0, 4.0, 5.0}, v_f64_4{2.0, 3.0, 4.0, 5.0}, v_f64_4{2.0, 3.0, 4.0, 5.0},
          v_f64_4{2.0, 3.0, 4.0, 5.0}
      };

      const auto actual = a * b;

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{2.0, 6.0, 12.0, 20.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{10.0, 18.0, 28.0, 40.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{18.0, 30.0, 44.0, 60.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{26.0, 42.0, 60.0, 80.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(dividesComponentWise) {
      const v_f64_4x4 a{
          v_f64_4{10.0, 20.0, 30.0, 40.0}, v_f64_4{50.0, 60.0, 70.0, 80.0}, v_f64_4{90.0, 100.0, 110.0, 120.0},
          v_f64_4{130.0, 140.0, 150.0, 160.0}
      };
      const v_f64_4x4 b{
          v_f64_4{2.0, 4.0, 5.0, 8.0}, v_f64_4{10.0, 12.0, 14.0, 16.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = a / b;

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{5.0, 5.0, 6.0, 5.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{5.0, 5.0, 5.0, 5.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{10.0, 10.0, 10.0, 10.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{10.0, 10.0, 10.0, 10.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(moduloComponentWise) {
      const v_f64_4x4 a{
          v_f64_4{10.0, 11.0, 12.0, 13.0}, v_f64_4{7.0, 8.0, 9.0, 10.0}, v_f64_4{5.0, 6.0, 7.0, 8.0},
          v_f64_4{3.0, 4.0, 5.0, 6.0}
      };
      const v_f64_4x4 b{v_f64_4{3.0}, v_f64_4{3.0}, v_f64_4{3.0}, v_f64_4{3.0}};

      const auto actual = a % b;

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{1.0, 2.0, 0.0, 1.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{1.0, 2.0, 0.0, 1.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{2.0, 0.0, 1.0, 2.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{0.0, 1.0, 2.0, 0.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(bitwiseAndOfIdenticalValuesReturnsValue) {
      const v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = a & a;

      Assert::IsTrue(allTrue(actual.soaX == a.soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == a.soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == a.soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == a.soaW), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(bitwiseOrOfIdenticalValuesReturnsValue) {
      const v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = a | a;

      Assert::IsTrue(allTrue(actual.soaX == a.soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == a.soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == a.soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == a.soaW), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(bitwiseXorOfIdenticalValuesReturnsZero) {
      const v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };

      const auto actual = a ^ a;
      const v_f64_4 expected{0.0};

      Assert::IsTrue(allTrue(actual.soaX == expected), L"soaX not zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == expected), L"soaY not zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == expected), L"soaZ not zero", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == expected), L"soaW not zero", LINE_INFO());
    }

    TEST_METHOD(compoundAddAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{v_f64_4{1.0}, v_f64_4{1.0}, v_f64_4{1.0}, v_f64_4{1.0}};

      a += b;

      Assert::IsTrue(allTrue(a.soaX == v_f64_4{2.0, 3.0, 4.0, 5.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == v_f64_4{6.0, 7.0, 8.0, 9.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == v_f64_4{10.0, 11.0, 12.0, 13.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == v_f64_4{14.0, 15.0, 16.0, 17.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundSubtractAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{10.0, 20.0, 30.0, 40.0}, v_f64_4{50.0, 60.0, 70.0, 80.0}, v_f64_4{90.0, 100.0, 110.0, 120.0},
          v_f64_4{130.0, 140.0, 150.0, 160.0}
      };
      const v_f64_4x4 b{v_f64_4{1.0}, v_f64_4{1.0}, v_f64_4{1.0}, v_f64_4{1.0}};

      a -= b;

      Assert::IsTrue(allTrue(a.soaX == v_f64_4{9.0, 19.0, 29.0, 39.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == v_f64_4{49.0, 59.0, 69.0, 79.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == v_f64_4{89.0, 99.0, 109.0, 119.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == v_f64_4{129.0, 139.0, 149.0, 159.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundMultiplyAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{v_f64_4{2.0}, v_f64_4{2.0}, v_f64_4{2.0}, v_f64_4{2.0}};

      a *= b;

      Assert::IsTrue(allTrue(a.soaX == v_f64_4{2.0, 4.0, 6.0, 8.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == v_f64_4{10.0, 12.0, 14.0, 16.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == v_f64_4{18.0, 20.0, 22.0, 24.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == v_f64_4{26.0, 28.0, 30.0, 32.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundDivideAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{2.0, 4.0, 6.0, 8.0}, v_f64_4{10.0, 12.0, 14.0, 16.0}, v_f64_4{18.0, 20.0, 22.0, 24.0},
          v_f64_4{26.0, 28.0, 30.0, 32.0}
      };
      const v_f64_4x4 b{v_f64_4{2.0}, v_f64_4{2.0}, v_f64_4{2.0}, v_f64_4{2.0}};

      a /= b;

      Assert::IsTrue(allTrue(a.soaX == v_f64_4{1.0, 2.0, 3.0, 4.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == v_f64_4{5.0, 6.0, 7.0, 8.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == v_f64_4{9.0, 10.0, 11.0, 12.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == v_f64_4{13.0, 14.0, 15.0, 16.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundModuloAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{10.0, 11.0, 12.0, 13.0}, v_f64_4{7.0, 8.0, 9.0, 10.0}, v_f64_4{5.0, 6.0, 7.0, 8.0},
          v_f64_4{3.0, 4.0, 5.0, 6.0}
      };
      const v_f64_4x4 b{v_f64_4{3.0}, v_f64_4{3.0}, v_f64_4{3.0}, v_f64_4{3.0}};

      a %= b;

      Assert::IsTrue(allTrue(a.soaX == v_f64_4{1.0, 2.0, 0.0, 1.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == v_f64_4{1.0, 2.0, 0.0, 1.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == v_f64_4{2.0, 0.0, 1.0, 2.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == v_f64_4{0.0, 1.0, 2.0, 0.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundBitwiseAndAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{a};

      a &= b;

      Assert::IsTrue(allTrue(a.soaX == b.soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == b.soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == b.soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == b.soaW), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundBitwiseOrAssignsComponentWise) {
      v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{a};

      a |= b;

      Assert::IsTrue(allTrue(a.soaX == b.soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == b.soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == b.soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == b.soaW), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(compoundBitwiseXorOfIdenticalValueYieldsZero) {
      v_f64_4x4 a{
          v_f64_4{1.0, 2.0, 3.0, 4.0}, v_f64_4{5.0, 6.0, 7.0, 8.0}, v_f64_4{9.0, 10.0, 11.0, 12.0},
          v_f64_4{13.0, 14.0, 15.0, 16.0}
      };
      const v_f64_4x4 b{a};

      a ^= b;

      const v_f64_4 expected{0.0};
      Assert::IsTrue(allTrue(a.soaX == expected), L"soaX not zero", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaY == expected), L"soaY not zero", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaZ == expected), L"soaZ not zero", LINE_INFO());
      Assert::IsTrue(allTrue(a.soaW == expected), L"soaW not zero", LINE_INFO());
    }
  };
}
