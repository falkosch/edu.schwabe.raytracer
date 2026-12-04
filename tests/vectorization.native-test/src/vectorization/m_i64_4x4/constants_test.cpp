#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_i64_4x4_ConstantsTest) {
  public:
    // element(row, column) is each element of the expected matrix, wrapped around to 32 bits
    template <typename Element>
    static void assertElements(const Element &element, const m_i64_4x4 &actual, const wchar_t *message) {
      for (auto row = Zero<ASizeT>(); row < m_i64_4x4::ROWS; ++row) {
        for (auto column = Zero<ASizeT>(); column < m_i64_4x4::COLUMNS; ++column) {
          const auto expected = static_cast<Int_64>(element(row, column));
          Assert::AreEqual(expected, actual[row * m_i64_4x4::COLUMNS + column], message, LINE_INFO());
        }
      }
    }

    TEST_METHOD(zeroHasAllElementsZero) {
      assertElements(
          [](ASizeT, ASizeT) {
            return 0;
          },
          Zero<m_i64_4x4>(), L"Zero"
      );
    }

    TEST_METHOD(identityHasOneOnTheDiagonal) {
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            return row == column ? 1 : 0;
          },
          Identity<m_i64_4x4>(), L"Identity"
      );
    }
  };
}
