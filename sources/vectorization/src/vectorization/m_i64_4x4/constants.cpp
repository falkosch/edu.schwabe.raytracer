#include "vectorization/m_i64_4x4.h"

#include "vectorization/v_i64_4/constants.h"

namespace vectorization {
  template <>
  m_i64_4x4 Zero<m_i64_4x4>() noexcept {
    return m_i64_4x4(Zero<m_i64_4x4::RowVectorType>());
  }

  template <>
  m_i64_4x4 Identity<m_i64_4x4>() noexcept {
    return {};
  }
}
