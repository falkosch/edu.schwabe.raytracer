#pragma once

#include "api.h"

#include "vectorization/constants.h"

namespace vectorization {
  template <>
  m_i32_4x4 Zero<m_i32_4x4>() noexcept;

  template <>
  m_i32_4x4 Identity<m_i32_4x4>() noexcept;
}
