#include "vectorization/v_i64_8/constants.h"

#include "vectorization/v_i64_4/constants.h"

namespace vectorization {
  template <>
  v_i64_8 NegativeOne<v_i64_8>() noexcept {
    return v_i64_8(NegativeOne<v_i64_8::HalfVectorType>());
  }

  template <>
  v_i64_8 One<v_i64_8>() noexcept {
    return v_i64_8(One<v_i64_8::HalfVectorType>());
  }

  template <>
  v_i64_8 Zero<v_i64_8>() noexcept {
    return v_i64_8(Zero<v_i64_8::HalfVectorType>());
  }
}
