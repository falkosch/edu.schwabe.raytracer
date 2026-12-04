#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_i32_4x4_TypeTest) {
  public:
    // element(row, column) is each element of the expected matrix, wrapped around to 32 bits
    template <typename Element>
    static void assertElements(const Element &element, const m_i32_4x4 &actual, const wchar_t *message) {
      for (auto row = Zero<ASizeT>(); row < m_i32_4x4::ROWS; ++row) {
        for (auto column = Zero<ASizeT>(); column < m_i32_4x4::COLUMNS; ++column) {
          const auto expected = static_cast<Int_32>(element(row, column));
          Assert::AreEqual(expected, actual[row * m_i32_4x4::COLUMNS + column], message, LINE_INFO());
        }
      }
    }

    // neither symmetric nor singular, with negative elements
    static Int_64 givenElement(const ASizeT row, const ASizeT column) {
      static constexpr std::array<Int_64, 16> Elements{2, -3, 5, 7, 11, 13, -17, 19, 23, 29, 31, -37, 41, 43, 47, 53};
      return Elements[row * 4 + column];
    }

    static m_i32_4x4 given() {
      alignas(XMM_ALIGNMENT) std::array<Int_32, 16> elements;
      for (auto i = Zero<ASizeT>(); i < elements.size(); ++i) {
        elements[i] = static_cast<Int_32>(givenElement(i / 4, i % 4));
      }
      return m_i32_4x4(elements);
    }

    TEST_METHOD(definesArchitecture) {
      Assert::AreEqual(ASizeT{4}, m_i32_4x4::ROWS, L"Rows mismatch", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, m_i32_4x4::COLUMNS, L"Columns mismatch", LINE_INFO());
      Assert::AreEqual(ASizeT{16}, m_i32_4x4::SIZE, L"Size mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<Int_32, m_i32_4x4::ValueType>, L"Value type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_4, m_i32_4x4::RowVectorType>, L"Row type mismatch", LINE_INFO());
      Assert::IsTrue(std::is_same_v<v_i32_4, m_i32_4x4::ColumnVectorType>, L"Column type mismatch", LINE_INFO());
#ifndef VECTORIZATION_HIGH_PRECISION
      Assert::IsTrue(std::is_same_v<MInt4x4, m_i32_4x4>, L"MInt4x4 alias", LINE_INFO());
#endif
    }

    TEST_METHOD(constructsIdentity) {
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            return row == column ? 1 : 0;
          },
          m_i32_4x4(), L"default"
      );
    }

    TEST_METHOD(constructsFromRows) {
      const m_i32_4x4 actual(v_i32_4(1, 2, 3, 4), v_i32_4(5, 6, 7, 8), v_i32_4(9, 10, 11, 12), v_i32_4(13, 14, 15, 16));
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            return row * 4 + column + 1;
          },
          actual, L"rows"
      );
    }

    TEST_METHOD(constructsAndAssignsTheSameRow) {
      const v_i32_4 row(1, 2, 3, 4);
      const auto expected = [](ASizeT, const ASizeT column) {
        return column + 1;
      };
      assertElements(expected, m_i32_4x4(row), L"constructed from a vector");
      assertElements(expected, m_i32_4x4(row.components), L"constructed from the packed type");
      m_i32_4x4 assigned;
      assigned = row.components;
      assertElements(expected, assigned, L"assigned from the packed type");
    }

    TEST_METHOD(constructsFromElements) {
      alignas(XMM_ALIGNMENT) std::array<Int_32, 16> elements;
      for (auto i = Zero<ASizeT>(); i < elements.size(); ++i) {
        elements[i] = static_cast<Int_32>(givenElement(i / 4, i % 4));
      }
      assertElements(givenElement, m_i32_4x4(elements), L"array");
      assertElements(givenElement, m_i32_4x4(elements.data()), L"pointer");
    }

    TEST_METHOD(readsAndWritesByIndex) {
      auto actual = given();
      const auto &constActual = actual;
      for (auto i = Zero<ASizeT>(); i < m_i32_4x4::SIZE; ++i) {
        const auto expected = static_cast<Int_32>(givenElement(i / 4, i % 4));
        Assert::AreEqual(expected, constActual[i], L"read by ASizeT", LINE_INFO());
        Assert::AreEqual(expected, constActual[static_cast<int>(i)], L"read by int", LINE_INFO());
      }
      actual[ASizeT{6}] = 1000;
      actual[15] = 2000;
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            const auto index = row * 4 + column;
            return index == 6 ? 1000 : index == 15 ? 2000 : givenElement(row, column);
          },
          actual, L"write by index"
      );
    }
  };
}
