#include "vectorization/m_ui32_4x4.h"

#include "vectorization/constants/masks.h"
#include "vectorization/constants/values.h"

namespace vectorization {
  template <>
  m_ui32_4x4 Zero<m_ui32_4x4>() noexcept {
    return m_ui32_4x4(Zero<m_ui32_4x4::PackedType>());
  }

  template <>
  m_ui32_4x4 Identity<m_ui32_4x4>() noexcept {
    return {};
  }
}
