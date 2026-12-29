#pragma once

#include "native.h"
#include "vectorization/v_f32_2.h"
#include "vectorization/v_f32_3.h"
#include "vectorization/v_f32_4.h"
#include "vectorization/v_f32_8.h"
#include "vectorization/v_f64_2.h"
#include "vectorization/v_f64_3.h"
#include "vectorization/v_f64_4.h"
#include "vectorization/v_f64_8.h"
#include "vectorization/v_i16_16.h"
#include "vectorization/v_i16_8.h"
#include "vectorization/v_i32_2.h"
#include "vectorization/v_i32_3.h"
#include "vectorization/v_i32_4.h"
#include "vectorization/v_i32_8.h"
#include "vectorization/v_i64_2.h"
#include "vectorization/v_i64_3.h"
#include "vectorization/v_i64_4.h"
#include "vectorization/v_i8_16.h"
#include "vectorization/v_ui16_16.h"
#include "vectorization/v_ui16_8.h"
#include "vectorization/v_ui32_2.h"
#include "vectorization/v_ui32_3.h"
#include "vectorization/v_ui32_4.h"
#include "vectorization/v_ui32_8.h"
#include "vectorization/v_ui64_2.h"
#include "vectorization/v_ui64_3.h"
#include "vectorization/v_ui64_4.h"
#include "vectorization/v_ui8_16.h"

namespace vectorization {
  template <>
  v_i32_4 convert<v_i32_4>(bool) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(bool) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(bool, bool) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(bool, bool) noexcept;

  // the masks of 64-bit lanes, as the 32-bit ones: one bool in every lane, two in x and y (z and w 0)
  template <>
  v_i64_4 convert<v_i64_4>(bool) noexcept;

  template <>
  v_ui64_4 convert<v_ui64_4>(bool) noexcept;

  template <>
  v_i64_4 convert<v_i64_4>(bool, bool) noexcept;

  template <>
  v_ui64_4 convert<v_ui64_4>(bool, bool) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui32_4 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui32_4 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui32_8 &v) noexcept;

  template <>
  v_f32_8 convert<v_f32_8>(const v_ui32_8 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i32_4 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_i32_4 &v) noexcept;

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_i32_4 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f32_4 &v) noexcept;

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
  [[nodiscard]] U convert(const v_f32_3 &v) noexcept;

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_3 &v) noexcept;

  // the vector with w = 0
  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f32_3 &v, v_f32_3::ValueType w) noexcept;

  // the vector with the given w
  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v, v_f32_3::ValueType w) noexcept;

  // The three-lane integers: x, y and z of the four-lane ones (drops w), the four-lane ones with w = 0 or the given w,
  // the bits as the other signedness (like static_cast), and from and to v_f32_3 like the four-lane ones
  template <typename U>
  [[nodiscard]] U convert(const v_i32_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui32_3 &v) noexcept;

  template <>
  v_i32_3 convert<v_i32_3>(const v_i32_4 &v) noexcept;

  template <>
  v_i32_3 convert<v_i32_3>(const v_i32_3 &v) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i32_3 &v, v_i32_3::ValueType w) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_3 &v, v_i32_3::ValueType w) noexcept;

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_ui32_4 &v) noexcept;

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_ui32_3 &v) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui32_3 &v, v_ui32_3::ValueType w) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_3 &v, v_ui32_3::ValueType w) noexcept;

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_i32_3 &v) noexcept;

  template <>
  v_i32_3 convert<v_i32_3>(const v_ui32_3 &v) noexcept;

  template <>
  v_f32_3 convert<v_f32_3>(const v_i32_3 &v) noexcept;

  template <>
  v_f32_3 convert<v_f32_3>(const v_ui32_3 &v) noexcept;

  // rounds to the nearest integer, halfway cases to the even one
  template <>
  v_i32_3 convert<v_i32_3>(const v_f32_3 &v) noexcept;

  // x, y and z of the vector, rounded like v_f32_3: drops w
  template <>
  v_i32_3 convert<v_i32_3>(const v_f32_4 &v) noexcept;

  // The two-lane integers: x and y of the four-lane ones (drops z and w), the four-lane ones with z = w = 0, the bits
  // as the other signedness (like static_cast), and from and to v_f32_2 like the four-lane ones
  template <typename U>
  [[nodiscard]] U convert(const v_i32_2 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui32_2 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f32_2 &v) noexcept;

  template <>
  v_i32_2 convert<v_i32_2>(const v_i32_4 &v) noexcept;

  template <>
  v_i32_2 convert<v_i32_2>(const v_i32_2 &v) noexcept;

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_2 &v) noexcept;

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_ui32_4 &v) noexcept;

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_ui32_2 &v) noexcept;

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_2 &v) noexcept;

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_i32_2 &v) noexcept;

  template <>
  v_i32_2 convert<v_i32_2>(const v_ui32_2 &v) noexcept;

  template <>
  v_f32_2 convert<v_f32_2>(const v_i32_2 &v) noexcept;

  template <>
  v_f32_2 convert<v_f32_2>(const v_ui32_2 &v) noexcept;

  // rounds to the nearest integer, halfway cases to the even one
  template <>
  v_i32_2 convert<v_i32_2>(const v_f32_2 &v) noexcept;

  // v_f32_2: x and y of v_f32_3 and v_f32_4, and those with the other components 0
  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_4 &v) noexcept;

  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_3 &v) noexcept;

  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_2 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_2 &v) noexcept;

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_2 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui64_2 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui64_2 &v) noexcept;

  template <>
  v_f32_2 convert<v_f32_2>(const v_ui64_2 &v) noexcept;

  // Lanes to twice as many bits: the values stay the same.

  template <typename U>
  [[nodiscard]] U convert(const v_i8_16 &v) noexcept;

  template <>
  v_i16_16 convert<v_i16_16>(const v_i8_16 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui8_16 &v) noexcept;

  template <>
  v_ui16_16 convert<v_ui16_16>(const v_ui8_16 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i16_8 &v) noexcept;

  template <>
  v_i32_8 convert<v_i32_8>(const v_i16_8 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui16_8 &v) noexcept;

  template <>
  v_ui32_8 convert<v_ui32_8>(const v_ui16_8 &v) noexcept;

  // Lanes to half as many bits: the lower ones, so that values out of range wrap around like the scalar conversions.

  template <typename U>
  [[nodiscard]] U convert(const v_i16_16 &v) noexcept;

  template <>
  v_i8_16 convert<v_i8_16>(const v_i16_16 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui16_16 &v) noexcept;

  template <>
  v_ui8_16 convert<v_ui8_16>(const v_ui16_16 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i32_8 &v) noexcept;

  template <>
  v_i16_8 convert<v_i16_8>(const v_i32_8 &v) noexcept;

  template <>
  v_ui16_8 convert<v_ui16_8>(const v_ui32_8 &v) noexcept;

  template <>
  v_f32_8 convert<v_f32_8>(const v_i32_8 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f32_8 &v) noexcept;

  // Rounds to the nearest integer, halfway cases to the even one
  template <>
  v_i32_8 convert<v_i32_8>(const v_f32_8 &v) noexcept;

  // Rounds to the nearest integer likewise, for values from 0 to below 2^31 (whole numbers to hash)
  template <>
  v_ui32_8 convert<v_ui32_8>(const v_f32_8 &v) noexcept;

  // Between single and double precision and from 32-bit integers to double precision, which is exact but for the
  // rounding to single precision.

  template <typename U>
  [[nodiscard]] U convert(const v_f64_4 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f64_8 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_f32_4 &v) noexcept;

  template <>
  v_f64_8 convert<v_f64_8>(const v_f32_8 &v) noexcept;

  template <>
  v_f32_4 convert<v_f32_4>(const v_f64_4 &v) noexcept;

  template <>
  v_f32_8 convert<v_f32_8>(const v_f64_8 &v) noexcept;

  // Rounds to the nearest integer, halfway cases to the even one, for values from 0 to below 2^31
  template <>
  v_ui32_8 convert<v_ui32_8>(const v_f64_8 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_i32_4 &v) noexcept;

  template <>
  v_f64_8 convert<v_f64_8>(const v_i32_8 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_ui32_4 &v) noexcept;

  template <>
  v_f64_8 convert<v_f64_8>(const v_ui32_8 &v) noexcept;

  // x, y and z of the vector: drops w
  template <>
  v_f64_3 convert<v_f64_3>(const v_f64_4 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f64_3 &v) noexcept;

  template <>
  v_f64_3 convert<v_f64_3>(const v_f64_3 &v) noexcept;

  // the vector with w = 0
  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f64_3 &v, v_f64_3::ValueType w) noexcept;

  // the vector with the given w
  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_3 &v, v_f64_3::ValueType w) noexcept;

  template <>
  v_f64_3 convert<v_f64_3>(const v_f32_3 &v) noexcept;

  // rounded to the nearest float
  template <>
  v_f32_3 convert<v_f32_3>(const v_f64_3 &v) noexcept;

  // Between 64-bit integers and doubles, exact for magnitudes below 2^51 (no instruction converts them before AVX-512):
  // the doubles round to the nearest integer, halfway cases to the even one. Other values give unspecified results.
  template <typename U>
  [[nodiscard]] U convert(const v_i64_4 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_i64_4 &v) noexcept;

  // x and y
  template <>
  v_f64_2 convert<v_f64_2>(const v_i64_4 &v) noexcept;

  template <>
  v_i64_4 convert<v_i64_4>(const v_f64_4 &v) noexcept;

  // As v_i64_4's, per half: rounded to the nearest integer, exact for magnitudes below 2^51
  template <>
  v_i64_8 convert<v_i64_8>(const v_f64_8 &v) noexcept;

  // The three-lane integers: x, y and z of the four-lane ones (drops w), the four-lane ones with w = 0 or the given w,
  // the bits as the other signedness (like static_cast), and from and to v_f64_3 as v_i64_4 and v_f64_4
  template <typename U>
  [[nodiscard]] U convert(const v_i64_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui64_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui64_4 &v) noexcept;

  template <>
  v_i64_3 convert<v_i64_3>(const v_i64_4 &v) noexcept;

  template <>
  v_i64_3 convert<v_i64_3>(const v_i64_3 &v) noexcept;

  template <>
  v_i64_4 convert<v_i64_4>(const v_i64_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i64_3 &v, v_i64_3::ValueType w) noexcept;

  template <>
  v_i64_4 convert<v_i64_4>(const v_i64_3 &v, v_i64_3::ValueType w) noexcept;

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_ui64_4 &v) noexcept;

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_ui64_3 &v) noexcept;

  template <>
  v_ui64_4 convert<v_ui64_4>(const v_ui64_3 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_ui64_3 &v, v_ui64_3::ValueType w) noexcept;

  template <>
  v_ui64_4 convert<v_ui64_4>(const v_ui64_3 &v, v_ui64_3::ValueType w) noexcept;

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_i64_3 &v) noexcept;

  template <>
  v_i64_3 convert<v_i64_3>(const v_ui64_3 &v) noexcept;

  template <>
  v_f64_3 convert<v_f64_3>(const v_i64_3 &v) noexcept;

  // rounds to the nearest integer, halfway cases to the even one (exact below 2^51, as above)
  template <>
  v_i64_3 convert<v_i64_3>(const v_f64_3 &v) noexcept;

  // x, y and z of the vector, rounded like v_f64_3: drops w
  template <>
  v_i64_3 convert<v_i64_3>(const v_f64_4 &v) noexcept;

  // Between two and four doubles: x and y, and the vector with z = w = 0
  template <>
  v_f64_2 convert<v_f64_2>(const v_f64_4 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_f64_2 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_2 &v) noexcept;

  // x and y, as v_f32_4's: rounded to the nearest integer
  template <>
  v_ui64_2 convert<v_ui64_2>(const v_f64_4 &v) noexcept;

  template <>
  v_f64_4 convert<v_f64_4>(const v_ui64_2 &v) noexcept;

  template <>
  v_f64_2 convert<v_f64_2>(const v_ui64_2 &v) noexcept;

  template <typename U>
  [[nodiscard]] U convert(const v_i64_2 &v) noexcept;

  // one lane at a time: exact up to 2^53
  template <>
  v_f64_2 convert<v_f64_2>(const v_i64_2 &v) noexcept;
}
