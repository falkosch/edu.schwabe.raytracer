#include "vectorization/v_f32_4x4.h"

#include "vectorization/v_f32_4/functions.h"
#include "vectorization/v_f32_4/operators.h"
#include "vectorization/v_i32_4/operators.h"

namespace vectorization {
  v_f32_4x4 operator-(const v_f32_4x4 &v) noexcept {
    return v_f32_4x4(-v.soaX, -v.soaY, -v.soaZ, -v.soaW);
  }

  v_f32_4x4 operator+(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return v_f32_4x4(a.soaX + b.soaX, a.soaY + b.soaY, a.soaZ + b.soaZ, a.soaW + b.soaW);
  }

  v_f32_4x4 operator-(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return v_f32_4x4(a.soaX - b.soaX, a.soaY - b.soaY, a.soaZ - b.soaZ, a.soaW - b.soaW);
  }

  v_f32_4x4 operator*(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return v_f32_4x4(a.soaX * b.soaX, a.soaY * b.soaY, a.soaZ * b.soaZ, a.soaW * b.soaW);
  }

  v_f32_4x4 operator/(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return v_f32_4x4(a.soaX / b.soaX, a.soaY / b.soaY, a.soaZ / b.soaZ, a.soaW / b.soaW);
  }

  v_f32_4x4 operator*(const v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &scale) noexcept {
    return v_f32_4x4(v.soaX * scale, v.soaY * scale, v.soaZ * scale, v.soaW * scale);
  }

  v_f32_4x4 operator*(const v_f32_4x4::SOAVectorType &scale, const v_f32_4x4 &v) noexcept {
    return v * scale;
  }

  v_f32_4x4 operator/(const v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &divisor) noexcept {
    return v * reciprocal(divisor);
  }

  v_f32_4x4 operator*(const v_f32_4x4 &v, const m_f32_4x4 &matrix) noexcept {
    const auto row0 = v_f32_4x4(matrix.row0);
    const auto row1 = v_f32_4x4(matrix.row1);
    const auto row2 = v_f32_4x4(matrix.row2);
    const auto row3 = v_f32_4x4(matrix.row3);
    return multiplyAdd(row0, v.soaX, multiplyAdd(row1, v.soaY, multiplyAdd(row2, v.soaZ, row3 * v.soaW)));
  }

  v_f32_4x4 &operator+=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    a = a + b;
    return a;
  }

  v_f32_4x4 &operator-=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    a = a - b;
    return a;
  }

  v_f32_4x4 &operator*=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    a = a * b;
    return a;
  }

  v_f32_4x4 &operator/=(v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    a = a / b;
    return a;
  }

  v_f32_4x4 &operator*=(v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &scale) noexcept {
    v = v * scale;
    return v;
  }

  v_f32_4x4 &operator/=(v_f32_4x4 &v, const v_f32_4x4::SOAVectorType &divisor) noexcept {
    v = v / divisor;
    return v;
  }

  v_f32_4x4::VectorBoolType operator==(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    const auto equalX = a.soaX == b.soaX;
    const auto equalY = a.soaY == b.soaY;
    const auto equalZ = a.soaZ == b.soaZ;
    const auto equalW = a.soaW == b.soaW;
    return equalX & equalY & equalZ & equalW;
  }

  v_f32_4x4::VectorBoolType operator!=(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    const auto differX = a.soaX != b.soaX;
    const auto differY = a.soaY != b.soaY;
    const auto differZ = a.soaZ != b.soaZ;
    const auto differW = a.soaW != b.soaW;
    return differX | differY | differZ | differW;
  }
}
