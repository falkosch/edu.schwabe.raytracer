#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(m_ui32_4x4_OperatorsTest) {
  public:
    // element(row, column) is each element of the expected matrix, wrapped around to 32 bits
    template <typename Element>
    static void assertElements(const Element &element, const m_ui32_4x4 &actual, const wchar_t *message) {
      for (auto row = Zero<ASizeT>(); row < m_ui32_4x4::ROWS; ++row) {
        for (auto column = Zero<ASizeT>(); column < m_ui32_4x4::COLUMNS; ++column) {
          const auto expected = static_cast<UInt_32>(element(row, column));
          Assert::AreEqual(expected, actual[row * m_ui32_4x4::COLUMNS + column], message, LINE_INFO());
        }
      }
    }

    // neither symmetric nor singular, with elements whose products wrap around
    static Int_64 givenElement(const ASizeT row, const ASizeT column) {
      static constexpr std::array<Int_64, 16> Elements{2,  3,  5,  7,  11, 0xFFFFFFF0, 17,         19,
                                                       23, 29, 31, 37, 41, 43,         0x80000001, 53};
      return Elements[row * 4 + column];
    }

    static m_ui32_4x4 given() {
      alignas(XMM_ALIGNMENT) std::array<UInt_32, 16> elements;
      for (auto i = Zero<ASizeT>(); i < elements.size(); ++i) {
        elements[i] = static_cast<UInt_32>(givenElement(i / 4, i % 4));
      }
      return m_ui32_4x4(elements);
    }

    static Int_64 otherElement(const ASizeT row, const ASizeT column) {
      return givenElement(column, (row + 1) % 4) + static_cast<Int_64>(row);
    }

    static m_ui32_4x4 other() {
      alignas(XMM_ALIGNMENT) std::array<UInt_32, 16> elements;
      for (auto i = Zero<ASizeT>(); i < elements.size(); ++i) {
        elements[i] = static_cast<UInt_32>(otherElement(i / 4, i % 4));
      }
      return m_ui32_4x4(elements);
    }

    TEST_METHOD(scalesByAScalar) {
      const auto expected = [](const ASizeT row, const ASizeT column) {
        return givenElement(row, column) * 3;
      };
      assertElements(expected, given() * UInt_32{3}, L"matrix * scalar");
      assertElements(expected, UInt_32{3} * given(), L"scalar * matrix");
    }

    TEST_METHOD(addsElements) {
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            return givenElement(row, column) + otherElement(row, column);
          },
          given() + other(), L"sum"
      );
    }

    TEST_METHOD(multipliesMatrices) {
      assertElements(
          [](const ASizeT row, const ASizeT column) {
            auto sum = Zero<UInt_64>();
            for (auto i = Zero<ASizeT>(); i < 4; ++i) {
              sum += static_cast<UInt_64>(givenElement(row, i)) * static_cast<UInt_64>(otherElement(i, column));
            }
            return sum;
          },
          given() * other(), L"product"
      );
      assertElements(givenElement, given() * Identity<m_ui32_4x4>(), L"times the identity");
      assertElements(givenElement, Identity<m_ui32_4x4>() * given(), L"the identity times");
    }

    TEST_METHOD(transformsVectors) {
      const auto vector = lanesOf<v_ui32_4>([](const ASizeT i) {
        return i + 2;
      });
      const auto sumOf = [](const auto &element) {
        auto sum = Zero<Int_64>();
        for (auto i = Zero<ASizeT>(); i < 4; ++i) {
          sum += element(i) * static_cast<Int_64>(i + 2);
        }
        return sum;
      };
      assertLanes(
          [&](const ASizeT row) {
            return sumOf([&](const ASizeT i) {
              return givenElement(row, i);
            });
          },
          given() * vector, L"matrix * vector", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT column) {
            return sumOf([&](const ASizeT i) {
              return givenElement(i, column);
            });
          },
          vector * given(), L"vector * matrix", LINE_INFO()
      );
    }
  };
}
