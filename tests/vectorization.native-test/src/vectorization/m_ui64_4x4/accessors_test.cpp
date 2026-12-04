#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_ui64_4x4_AccessorsTest) {
  public:
    // element(row, column) is each element of the expected matrix, wrapped around to 64 bits
    template <typename Element>
    static void assertElements(const Element &element, const m_ui64_4x4 &actual, const wchar_t *message) {
      for (auto row = Zero<ASizeT>(); row < m_ui64_4x4::ROWS; ++row) {
        for (auto column = Zero<ASizeT>(); column < m_ui64_4x4::COLUMNS; ++column) {
          const auto expected = static_cast<UInt_64>(element(row, column));
          Assert::AreEqual(expected, actual[row * m_ui64_4x4::COLUMNS + column], message, LINE_INFO());
        }
      }
    }

    // neither symmetric nor singular, with elements whose products wrap around
    static UInt_64 givenElement(const ASizeT row, const ASizeT column) {
      static constexpr std::array<UInt_64, 16> Elements{2,  3,  5,  7,  11, 0xFFFFFFFFFFFFFFF0, 17, 19, 23,
                                                        29, 31, 37, 41, 43, 0x8000000000000001, 53};
      return Elements[row * 4 + column];
    }

    static m_ui64_4x4 given() {
      alignas(YMM_ALIGNMENT) std::array<UInt_64, 16> elements;
      for (auto i = Zero<ASizeT>(); i < elements.size(); ++i) {
        elements[i] = static_cast<UInt_64>(givenElement(i / 4, i % 4));
      }
      return m_ui64_4x4(elements);
    }

    TEST_METHOD(readsEveryRowAndColumn) {
      const auto matrix = given();
      forEachIndex<4>([&]<ASizeT Index>() {
        assertLanes(
            [](const ASizeT i) {
              return givenElement(Index, i);
            },
            row<Index>(matrix), L"row", LINE_INFO()
        );
        assertLanes(
            [](const ASizeT i) {
              return givenElement(i, Index);
            },
            column<Index>(matrix), L"column", LINE_INFO()
        );
      });
    }

    TEST_METHOD(replacesOnlyItsRowOrColumn) {
      const v_ui64_4 replacement(100, 200, 300, 400);
      forEachIndex<4>([&]<ASizeT Index>() {
        assertElements(
            [](const ASizeT row, const ASizeT column) {
              return row == Index ? static_cast<UInt_64>(column + 1) * 100 : givenElement(row, column);
            },
            replaceRow<Index>(given(), replacement), L"replaceRow"
        );
        assertElements(
            [](const ASizeT row, const ASizeT column) {
              return column == Index ? static_cast<UInt_64>(row + 1) * 100 : givenElement(row, column);
            },
            replaceColumn<Index>(given(), replacement), L"replaceColumn"
        );
      });
    }
  };
}
