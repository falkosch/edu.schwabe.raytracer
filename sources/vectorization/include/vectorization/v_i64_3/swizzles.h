#pragma once

#include "type.h"

#include "vectorization/v_i64_4/swizzles.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y, ASizeT Z>
  // generic swizzle
  v_i64_3 swizzle(const v_i64_3 &v) noexcept {
    static_assert(X < v_i64_3::SIZE, "Index X is out of range");
    static_assert(Y < v_i64_3::SIZE, "Index Y is out of range");
    static_assert(Z < v_i64_3::SIZE, "Index Z is out of range");
    return swizzle<X, Y, Z, VectorIndices::W>(v_i64_4(v.components)).components;
  }

  v_i64_3 xxx(const v_i64_3 &v) noexcept;
  v_i64_3 xxy(const v_i64_3 &v) noexcept;
  v_i64_3 xxz(const v_i64_3 &v) noexcept;
  v_i64_3 xyx(const v_i64_3 &v) noexcept;
  v_i64_3 xyy(const v_i64_3 &v) noexcept;
  v_i64_3 xzx(const v_i64_3 &v) noexcept;
  v_i64_3 xzy(const v_i64_3 &v) noexcept;
  v_i64_3 xzz(const v_i64_3 &v) noexcept;
  v_i64_3 yxx(const v_i64_3 &v) noexcept;
  v_i64_3 yxy(const v_i64_3 &v) noexcept;
  v_i64_3 yxz(const v_i64_3 &v) noexcept;
  v_i64_3 yyx(const v_i64_3 &v) noexcept;
  v_i64_3 yyy(const v_i64_3 &v) noexcept;
  v_i64_3 yyz(const v_i64_3 &v) noexcept;
  v_i64_3 yzx(const v_i64_3 &v) noexcept;
  v_i64_3 yzy(const v_i64_3 &v) noexcept;
  v_i64_3 yzz(const v_i64_3 &v) noexcept;
  v_i64_3 zxx(const v_i64_3 &v) noexcept;
  v_i64_3 zxy(const v_i64_3 &v) noexcept;
  v_i64_3 zxz(const v_i64_3 &v) noexcept;
  v_i64_3 zyx(const v_i64_3 &v) noexcept;
  v_i64_3 zyy(const v_i64_3 &v) noexcept;
  v_i64_3 zyz(const v_i64_3 &v) noexcept;
  v_i64_3 zzx(const v_i64_3 &v) noexcept;
  v_i64_3 zzy(const v_i64_3 &v) noexcept;
  v_i64_3 zzz(const v_i64_3 &v) noexcept;
}
