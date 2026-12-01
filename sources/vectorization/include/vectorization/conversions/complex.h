#pragma once

#include "native.h"
// #include "vectorization/v_ui8_16.h"
// #include "vectorization/v_ui8_32.h"
// #include "vectorization/v_i8_16.h"
// #include "vectorization/v_i8_32.h"
// #include "vectorization/v_ui16_8.h"
// #include "vectorization/v_ui16_16.h"
// #include "vectorization/v_i16_8.h"
// #include "vectorization/v_i16_16.h"
#include "vectorization/v_ui32_4.h"
#include "vectorization/v_ui32_8.h"
// #include "vectorization/m_ui32_4x4.h"
#include "vectorization/v_i32_4.h"
// #include "vectorization/v_i32_8.h"
// #include "vectorization/m_i32_4x4.h"
#include "vectorization/v_f32_3.h"
#include "vectorization/v_f32_4.h"
#include "vectorization/v_f32_8.h"
// #include "vectorization/v_f32_4x4.h"
#include "vectorization/m_f32_4x4.h"
#include "vectorization/v_ui64_2.h"
#include "vectorization/v_ui64_4.h"
#include "vectorization/v_i64_2.h"
#include "vectorization/v_i64_4.h"
#include "vectorization/v_f64_2.h"
#include "vectorization/v_f64_4.h"

namespace vectorization {
  template <>
  v_i32_4 convert<v_i32_4>(bool) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(bool) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(bool, bool) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(bool, bool) noexcept;

  template <typename U>
  U convert(const v_ui32_4 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui32_4 &v) noexcept;

  template <typename U>
  U convert(const v_ui32_8 &v) noexcept;

  template <>
  v_f32_8 convert<v_f32_8>(const v_ui32_8 &v) noexcept;

  template <typename U>
  U convert(const v_i32_4 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_i32_4 &v) noexcept;

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_i32_4 &v) noexcept;

  template <typename U>
  U convert(const v_f32_4 &v) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(const v_f32_4 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_4 &v) noexcept;

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_f32_4 &v) noexcept;

  // x, y and z of the vector: drops w
  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_4 &v) noexcept;

  template <typename U>
  U convert(const v_f32_3 &v) noexcept;

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_3 &v) noexcept;

  // the vector with w = 0
  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v) noexcept;

  template <typename U>
  U convert(const v_f32_3 &v, v_f32_3::ValueType w) noexcept;

  // the vector with the given w
  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v, v_f32_3::ValueType w) noexcept;

  template <typename U>
  U convert(const v_ui64_2 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui64_2 &v) noexcept;
}
