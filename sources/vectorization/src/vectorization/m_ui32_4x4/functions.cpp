#include "vectorization/m_ui32_4x4/functions.h"

#include "vectorization/m_ui32_4x4/accessors.h"
#include "vectorization/m_ui32_4x4/operators.h"

#include "vectorization/v_ui32_4/functions.h"
#include "vectorization/v_ui32_4/operators.h"

namespace vectorization {
  m_ui32_4x4 transpose(const m_ui32_4x4 &matrix) noexcept {
    return m_ui32_4x4(
        column<VectorIndices::X>(matrix), column<VectorIndices::Y>(matrix), column<VectorIndices::Z>(matrix),
        column<VectorIndices::W>(matrix)
    );
  }

  m_ui32_4x4 translate(const m_ui32_4x4 &matrix, const m_ui32_4x4::RowVectorType &translation) noexcept {
    const auto position = oneW(translation);
    return replaceColumn<VectorIndices::W>(matrix, matrix * position);
  }

  m_ui32_4x4 scale(const m_ui32_4x4 &matrix, const m_ui32_4x4::RowVectorType &scale) noexcept {
    const auto factors = oneW(scale);
    return m_ui32_4x4(matrix.row0 * factors, matrix.row1 * factors, matrix.row2 * factors, matrix.row3 * factors);
  }
}
