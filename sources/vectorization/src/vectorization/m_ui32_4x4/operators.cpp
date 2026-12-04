#include "vectorization/m_ui32_4x4/operators.h"

#include "vectorization/v_ui32_4/operators.h"
#include "vectorization/v_ui32_4/swizzles.h"

namespace vectorization {
  m_ui32_4x4 operator*(const m_ui32_4x4 &matrix, const m_ui32_4x4::ValueType scale) noexcept {
    const auto broadcast = m_ui32_4x4::RowVectorType(scale);
    return m_ui32_4x4(
        matrix.row0 * broadcast, matrix.row1 * broadcast, matrix.row2 * broadcast, matrix.row3 * broadcast
    );
  }

  m_ui32_4x4 operator*(const m_ui32_4x4::ValueType scale, const m_ui32_4x4 &matrix) noexcept {
    return matrix * scale;
  }

  m_ui32_4x4 operator+(const m_ui32_4x4 &a, const m_ui32_4x4 &b) noexcept {
    return m_ui32_4x4(a.row0 + b.row0, a.row1 + b.row1, a.row2 + b.row2, a.row3 + b.row3);
  }

  m_ui32_4x4 operator*(const m_ui32_4x4 &a, const m_ui32_4x4 &b) noexcept {
    return m_ui32_4x4(a.row0 * b, a.row1 * b, a.row2 * b, a.row3 * b);
  }

  m_ui32_4x4::RowVectorType operator*(const m_ui32_4x4 &matrix, const m_ui32_4x4::RowVectorType &vector) noexcept {
    return _mm_hadd_epi32(
        _mm_hadd_epi32((vector * matrix.row0).components, (vector * matrix.row1).components),
        _mm_hadd_epi32((vector * matrix.row2).components, (vector * matrix.row3).components)
    );
  }

  m_ui32_4x4::ColumnVectorType
  operator*(const m_ui32_4x4::ColumnVectorType &vector, const m_ui32_4x4 &matrix) noexcept {
    return (xxxx(vector) * matrix.row0 + yyyy(vector) * matrix.row1)
           + (zzzz(vector) * matrix.row2 + wwww(vector) * matrix.row3);
  }
}
