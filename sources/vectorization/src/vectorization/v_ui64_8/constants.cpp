#include "vectorization/v_ui64_8/constants.h"

#include "vectorization/v_ui64_4/constants.h"

namespace vectorization {
  template <>
  v_ui64_8 One<v_ui64_8>() noexcept {
    return v_ui64_8(One<v_ui64_8::HalfVectorType>());
  }

  template <>
  v_ui64_8 Zero<v_ui64_8>() noexcept {
    return v_ui64_8(Zero<v_ui64_8::HalfVectorType>());
  }

  template <>
  v_ui64_8 OneX<v_ui64_8>() noexcept {
    return v_ui64_8(OneX<v_ui64_8::HalfVectorType>());
  }

  template <>
  v_ui64_8 OneY<v_ui64_8>() noexcept {
    return v_ui64_8(OneY<v_ui64_8::HalfVectorType>());
  }

  template <>
  v_ui64_8 OneZ<v_ui64_8>() noexcept {
    return v_ui64_8(OneZ<v_ui64_8::HalfVectorType>());
  }

  template <>
  v_ui64_8 OneW<v_ui64_8>() noexcept {
    return v_ui64_8(OneW<v_ui64_8::HalfVectorType>());
  }
}
