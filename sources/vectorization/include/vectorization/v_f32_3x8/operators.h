#pragma once

#include "type.h"

#include "vectorization/m_f32_4x4/type.h"

namespace vectorization {
  v_f32_3x8 operator-(const v_f32_3x8 &v) noexcept;

  // component-wise
  v_f32_3x8 operator+(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 operator-(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 operator*(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 operator/(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;

  // each lane's vector by the lane's scale; the division takes one reciprocal per lane
  v_f32_3x8 operator*(const v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &scale) noexcept;
  v_f32_3x8 operator*(const v_f32_3x8::SOAVectorType &scale, const v_f32_3x8 &v) noexcept;
  v_f32_3x8 operator/(const v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &divisor) noexcept;

  // Each lane's vector as a row vector (x, y, z, 0) times the matrix, without the result's fourth component: the
  // matrix's first three rows weighted by the lane's components
  v_f32_3x8 operator*(const v_f32_3x8 &v, const m_f32_4x4 &matrix) noexcept;

  v_f32_3x8 &operator+=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 &operator-=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 &operator*=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 &operator/=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8 &operator*=(v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &scale) noexcept;
  v_f32_3x8 &operator/=(v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &divisor) noexcept;

  // Lane by lane, each lane's vectors as a whole: true where all their components are equal (==), where any differs
  // (!=, also where one is NaN)
  v_f32_3x8::VectorBoolType operator==(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
  v_f32_3x8::VectorBoolType operator!=(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept;
}
