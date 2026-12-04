#include "vectorization/m_ui64_4x4.h"

#include "vectorization/v_ui64_4/constants.h"

namespace vectorization {
  template <>
  m_ui64_4x4 Zero<m_ui64_4x4>() noexcept {
    return m_ui64_4x4(Zero<m_ui64_4x4::RowVectorType>());
  }

  template <>
  m_ui64_4x4 Identity<m_ui64_4x4>() noexcept {
    return {};
  }
}
