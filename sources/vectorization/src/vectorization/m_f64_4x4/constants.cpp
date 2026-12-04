#include "vectorization/m_f64_4x4.h"

#include "vectorization/v_f64_4/constants.h"

namespace vectorization {
  template <>
  m_f64_4x4 Zero<m_f64_4x4>() noexcept {
    return m_f64_4x4(Zero<m_f64_4x4::RowVectorType>());
  }

  template <>
  m_f64_4x4 Identity<m_f64_4x4>() noexcept {
    return {};
  }
}
