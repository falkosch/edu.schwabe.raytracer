#include "vectorization/v_f32_3x8.h"

#include "vectorization/v_f32_3/type.h"
#include "vectorization/v_f32_8/functions.h"
#include "vectorization/v_f32_8/operators.h"
#include "vectorization/v_i32_8/operators.h"

namespace vectorization {
  v_f32_3x8 operator-(const v_f32_3x8 &v) noexcept {
    return v_f32_3x8(-v.soaX, -v.soaY, -v.soaZ);
  }

  v_f32_3x8 operator+(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return v_f32_3x8(a.soaX + b.soaX, a.soaY + b.soaY, a.soaZ + b.soaZ);
  }

  v_f32_3x8 operator-(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return v_f32_3x8(a.soaX - b.soaX, a.soaY - b.soaY, a.soaZ - b.soaZ);
  }

  v_f32_3x8 operator*(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return v_f32_3x8(a.soaX * b.soaX, a.soaY * b.soaY, a.soaZ * b.soaZ);
  }

  v_f32_3x8 operator/(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return v_f32_3x8(a.soaX / b.soaX, a.soaY / b.soaY, a.soaZ / b.soaZ);
  }

  v_f32_3x8 operator*(const v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &scale) noexcept {
    return v_f32_3x8(v.soaX * scale, v.soaY * scale, v.soaZ * scale);
  }

  v_f32_3x8 operator*(const v_f32_3x8::SOAVectorType &scale, const v_f32_3x8 &v) noexcept {
    return v * scale;
  }

  v_f32_3x8 operator/(const v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &divisor) noexcept {
    return v * reciprocal(divisor);
  }

  v_f32_3x8 operator*(const v_f32_3x8 &v, const m_f32_4x4 &matrix) noexcept {
    const auto row0 = v_f32_3x8(v_f32_3(matrix.row0.components));
    const auto row1 = v_f32_3x8(v_f32_3(matrix.row1.components));
    const auto row2 = v_f32_3x8(v_f32_3(matrix.row2.components));
    return multiplyAdd(row0, v.soaX, multiplyAdd(row1, v.soaY, row2 * v.soaZ));
  }

  v_f32_3x8 &operator+=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    a = a + b;
    return a;
  }

  v_f32_3x8 &operator-=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    a = a - b;
    return a;
  }

  v_f32_3x8 &operator*=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    a = a * b;
    return a;
  }

  v_f32_3x8 &operator/=(v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    a = a / b;
    return a;
  }

  v_f32_3x8 &operator*=(v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &scale) noexcept {
    v = v * scale;
    return v;
  }

  v_f32_3x8 &operator/=(v_f32_3x8 &v, const v_f32_3x8::SOAVectorType &divisor) noexcept {
    v = v / divisor;
    return v;
  }

  v_f32_3x8::VectorBoolType operator==(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    const auto equalX = a.soaX == b.soaX;
    const auto equalY = a.soaY == b.soaY;
    const auto equalZ = a.soaZ == b.soaZ;
    return equalX & equalY & equalZ;
  }

  v_f32_3x8::VectorBoolType operator!=(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    const auto differX = a.soaX != b.soaX;
    const auto differY = a.soaY != b.soaY;
    const auto differZ = a.soaZ != b.soaZ;
    return differX | differY | differZ;
  }
}
