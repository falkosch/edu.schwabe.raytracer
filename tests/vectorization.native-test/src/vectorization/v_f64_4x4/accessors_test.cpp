#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x4_AccessorsTest) {
  public:
    TEST_METHOD(readsEverySoaSlice) {
      const v_f64_4 soaX{1.0, 5.0, 9.0, 13.0};
      const v_f64_4 soaY{2.0, 6.0, 10.0, 14.0};
      const v_f64_4 soaZ{3.0, 7.0, 11.0, 15.0};
      const v_f64_4 soaW{4.0, 8.0, 12.0, 16.0};
      const v_f64_4x4 m{soaX, soaY, soaZ, soaW};

      Assert::IsTrue(allTrue(soa<VectorIndices::X>(m) == soaX), L"soa<X> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Y>(m) == soaY), L"soa<Y> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::Z>(m) == soaZ), L"soa<Z> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(soa<VectorIndices::W>(m) == soaW), L"soa<W> mismatch", LINE_INFO());
    }

    TEST_METHOD(writesEverySoaSlice) {
      v_f64_4x4 m{};
      const v_f64_4 newX{10.0, 20.0, 30.0, 40.0};
      const v_f64_4 newY{50.0, 60.0, 70.0, 80.0};
      const v_f64_4 newZ{90.0, 100.0, 110.0, 120.0};
      const v_f64_4 newW{130.0, 140.0, 150.0, 160.0};

      soa<VectorIndices::X>(m, newX);
      soa<VectorIndices::Y>(m, newY);
      soa<VectorIndices::Z>(m, newZ);
      soa<VectorIndices::W>(m, newW);

      Assert::IsTrue(allTrue(m.soaX == newX), L"soa<X> write mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaY == newY), L"soa<Y> write mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaZ == newZ), L"soa<Z> write mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaW == newW), L"soa<W> write mismatch", LINE_INFO());
    }

    TEST_METHOD(readsEveryAosVector) {
      const v_f64_4x4 m{
          v_f64_4{1.0, 5.0, 9.0, 13.0}, v_f64_4{2.0, 6.0, 10.0, 14.0}, v_f64_4{3.0, 7.0, 11.0, 15.0},
          v_f64_4{4.0, 8.0, 12.0, 16.0}
      };

      Assert::IsTrue(allTrue(aos<0>(m) == v_f64_4{1.0, 2.0, 3.0, 4.0}), L"aos<0> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(aos<1>(m) == v_f64_4{5.0, 6.0, 7.0, 8.0}), L"aos<1> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(aos<2>(m) == v_f64_4{9.0, 10.0, 11.0, 12.0}), L"aos<2> mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(aos<3>(m) == v_f64_4{13.0, 14.0, 15.0, 16.0}), L"aos<3> mismatch", LINE_INFO());
    }

    TEST_METHOD(writesEveryAosVector) {
      v_f64_4x4 m{};

      aos<0>(m, v_f64_4{1.0, 2.0, 3.0, 4.0});
      aos<1>(m, v_f64_4{5.0, 6.0, 7.0, 8.0});
      aos<2>(m, v_f64_4{9.0, 10.0, 11.0, 12.0});
      aos<3>(m, v_f64_4{13.0, 14.0, 15.0, 16.0});

      Assert::IsTrue(allTrue(m.soaX == v_f64_4{1.0, 5.0, 9.0, 13.0}), L"soaX after aos writes mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaY == v_f64_4{2.0, 6.0, 10.0, 14.0}), L"soaY after aos writes mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaZ == v_f64_4{3.0, 7.0, 11.0, 15.0}), L"soaZ after aos writes mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(m.soaW == v_f64_4{4.0, 8.0, 12.0, 16.0}), L"soaW after aos writes mismatch", LINE_INFO());
    }

    TEST_METHOD(aosWriteLeavesOtherIndicesUntouched) {
      v_f64_4x4 m{
          v_f64_4{1.0, 5.0, 9.0, 13.0}, v_f64_4{2.0, 6.0, 10.0, 14.0}, v_f64_4{3.0, 7.0, 11.0, 15.0},
          v_f64_4{4.0, 8.0, 12.0, 16.0}
      };

      aos<2>(m, v_f64_4{99.0, 98.0, 97.0, 96.0});

      Assert::IsTrue(allTrue(aos<0>(m) == v_f64_4{1.0, 2.0, 3.0, 4.0}), L"aos<0> changed", LINE_INFO());
      Assert::IsTrue(allTrue(aos<1>(m) == v_f64_4{5.0, 6.0, 7.0, 8.0}), L"aos<1> changed", LINE_INFO());
      Assert::IsTrue(allTrue(aos<2>(m) == v_f64_4{99.0, 98.0, 97.0, 96.0}), L"aos<2> write mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(aos<3>(m) == v_f64_4{13.0, 14.0, 15.0, 16.0}), L"aos<3> changed", LINE_INFO());
    }
  };
}
