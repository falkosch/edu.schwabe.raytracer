#include "vectorization/m_i32_4x4.h"

#include "vectorization/constants/masks.h"
#include "vectorization/constants/values.h"

namespace vectorization {
  template <>
  m_i32_4x4 Zero<m_i32_4x4>() noexcept {
    return m_i32_4x4(Zero<m_i32_4x4::PackedType>());
  }

  template <>
  m_i32_4x4 Identity<m_i32_4x4>() noexcept {
    return {};
  }
}
