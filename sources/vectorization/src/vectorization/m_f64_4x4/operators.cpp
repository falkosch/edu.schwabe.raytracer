#include "vectorization/m_f64_4x4.h"

#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/swizzles.h"

#include "vectorization/functions/multiply_add.h"

namespace vectorization {
  m_f64_4x4 operator*(const m_f64_4x4 &matrix, const m_f64_4x4::ValueType scale) noexcept {
    const auto broadcast = m_f64_4x4::RowVectorType(scale);
    return m_f64_4x4(
        matrix.row0 * broadcast, matrix.row1 * broadcast, matrix.row2 * broadcast, matrix.row3 * broadcast
    );
  }

  m_f64_4x4 operator*(const m_f64_4x4::ValueType scale, const m_f64_4x4 &matrix) noexcept {
    return matrix * scale;
  }

  m_f64_4x4 operator+(const m_f64_4x4 &a, const m_f64_4x4 &b) noexcept {
    return m_f64_4x4(a.row0 + b.row0, a.row1 + b.row1, a.row2 + b.row2, a.row3 + b.row3);
  }

  m_f64_4x4 operator*(const m_f64_4x4 &a, const m_f64_4x4 &b) noexcept {
    return m_f64_4x4(a.row0 * b, a.row1 * b, a.row2 * b, a.row3 * b);
  }

  m_f64_4x4::RowVectorType operator*(const m_f64_4x4 &matrix, const m_f64_4x4::RowVectorType &vector) noexcept {
    // The products' sums (x + y) + (z + w), as the 32-bit matrices' horizontal adds take them
    const auto products =
        transpose(m_f64_4x4(vector * matrix.row0, vector * matrix.row1, vector * matrix.row2, vector * matrix.row3));
    return (products.row0 + products.row1) + (products.row2 + products.row3);
  }

  m_f64_4x4::ColumnVectorType operator*(const m_f64_4x4::ColumnVectorType &vector, const m_f64_4x4 &matrix) noexcept {
    return multiplyAdd(
        zzzz(vector), matrix.row2,
        multiplyAdd(yyyy(vector), matrix.row1, multiplyAdd(xxxx(vector), matrix.row0, wwww(vector) * matrix.row3))
    );
  }
}
