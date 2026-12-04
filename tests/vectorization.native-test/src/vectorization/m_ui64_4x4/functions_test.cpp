#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_ui64_4x4_FunctionsTest) {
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

    TEST_METHOD(transposes) {
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            return givenElement(column, row);
          },
          transpose(given()), L"transpose"
      );
    }

    TEST_METHOD(translateMovesPoints) {
      const auto matrix = translate(Identity<m_ui64_4x4>(), v_ui64_4(3, 4, 5, 0));
      assertLanes(
          [](const ASizeT i) {
            return std::array<Int_64, 4>{13, 24, 35, 1}[i];
          },
          matrix * v_ui64_4(10, 20, 30, 1), L"translated point", LINE_INFO()
      );
    }

    TEST_METHOD(translateMultipliesByTheTranslation) {
      // w of the vector doesn't count
      const auto actual = translate(given(), v_ui64_4(3, 4, 5, 99));
      const auto expected =
          given() * m_ui64_4x4(v_ui64_4(1, 0, 0, 3), v_ui64_4(0, 1, 0, 4), v_ui64_4(0, 0, 1, 5), v_ui64_4(0, 0, 0, 1));
      assertElements(
          [&](const ASizeT row, const ASizeT column) {
            return expected[row * 4 + column];
          },
          actual, L"product"
      );
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            constexpr std::array<Int_64, 4> Translation{3, 4, 5, 1};
            auto moved = Zero<UInt_64>();
            for (auto i = Zero<ASizeT>(); i < Translation.size(); ++i) {
              moved += givenElement(row, i) * Translation[i];
            }
            return column == 3 ? moved : givenElement(row, column);
          },
          actual, L"last column"
      );
    }

    TEST_METHOD(scaleMultipliesTheColumns) {
      // w of the vector doesn't count
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            constexpr std::array<Int_64, 4> Scale{3, 4, 5, 1};
            return givenElement(row, column) * Scale[column];
          },
          scale(given(), v_ui64_4(3, 4, 5, 99)), L"scale"
      );
    }
  };
}
