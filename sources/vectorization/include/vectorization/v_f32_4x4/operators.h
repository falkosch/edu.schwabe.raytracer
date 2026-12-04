#pragma once

#include "type.h"

#include "vectorization/m_f32_4x4/type.h"

namespace vectorization {
  v_f32_4x4 operator-(const v_f32_4x4 &v) noexcept;

  // component-wise
  v_f32_4x4 operator+(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 operator-(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 operator*(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 operator/(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;

  // each lane's vector by the lane's scale: a soa vector, one scale per lane (of the aos vectors' type,
  // but not an aos vector); the division takes one reciprocal per lane
  v_f32_4x4 operator*(const v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &scale) noexcept;
  v_f32_4x4 operator*(const v_f32_4x4::SOAVectorType &scale, const v_f32_4x4 &v) noexcept;
  v_f32_4x4 operator/(const v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &divisor) noexcept;

  // Each lane's vector as a row vector (x, y, z, w) times the matrix: the matrix's rows weighted by the lane's
  // components
  v_f32_4x4 operator*(const v_f32_4x4 &v, const m_f32_4x4 &matrix) noexcept;

  v_f32_4x4 &operator+=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 &operator-=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 &operator*=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 &operator/=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4 &operator*=(v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &scale) noexcept;
  v_f32_4x4 &operator/=(v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &divisor) noexcept;

  // Lane by lane, each lane's vectors as a whole: true where all their components are equal (==), where any differs
  // (!=, also where one is NaN)
  v_f32_4x4::VectorBoolType operator==(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
  v_f32_4x4::VectorBoolType operator!=(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;
}
