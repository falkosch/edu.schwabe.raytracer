#pragma once

#include "type.h"

namespace vectorization {
  m_i32_4x4 transpose(const m_i32_4x4 &matrix) noexcept;

  // matrix * T, where T translates by x, y and z of the vector
  m_i32_4x4 translate(const m_i32_4x4 &matrix, const m_i32_4x4::RowVectorType &translation) noexcept;

  // matrix * S, where S scales by x, y and z of the vector
  m_i32_4x4 scale(const m_i32_4x4 &matrix, const m_i32_4x4::RowVectorType &scale) noexcept;
}
