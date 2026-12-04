#pragma once

#include "type.h"

namespace vectorization {
  m_ui32_4x4 operator*(const m_ui32_4x4 &matrix, m_ui32_4x4::ValueType scale) noexcept;
  m_ui32_4x4 operator*(m_ui32_4x4::ValueType scale, const m_ui32_4x4 &matrix) noexcept;

  m_ui32_4x4 operator+(const m_ui32_4x4 &a, const m_ui32_4x4 &b) noexcept;

  // matrix multiplication of two given matrices
  m_ui32_4x4 operator*(const m_ui32_4x4 &a, const m_ui32_4x4 &b) noexcept;

  // matrix times vector transformation
  m_ui32_4x4::RowVectorType operator*(const m_ui32_4x4 &matrix, const m_ui32_4x4::RowVectorType &vector) noexcept;

  // vector times matrix transformation
  m_ui32_4x4::ColumnVectorType operator*(const m_ui32_4x4::ColumnVectorType &vector, const m_ui32_4x4 &matrix) noexcept;
}
