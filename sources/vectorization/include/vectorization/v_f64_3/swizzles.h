#pragma once

#include "type.h"
#include "vectorization/v_f64_4/swizzles.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y, ASizeT Z>
  // generic swizzle
  v_f64_3 swizzle(const v_f64_3 &v) noexcept {
    static_assert(X < v_f64_3::SIZE, "Index X is out of range");
    static_assert(Y < v_f64_3::SIZE, "Index Y is out of range");
    static_assert(Z < v_f64_3::SIZE, "Index Z is out of range");
    return swizzle<X, Y, Z, VectorIndices::W>(v_f64_4(v.components)).components;
  }

  v_f64_3 xxx(const v_f64_3 &v) noexcept;

  v_f64_3 xxy(const v_f64_3 &v) noexcept;

  v_f64_3 xxz(const v_f64_3 &v) noexcept;

  v_f64_3 xyx(const v_f64_3 &v) noexcept;

  v_f64_3 xyy(const v_f64_3 &v) noexcept;

  v_f64_3 xzx(const v_f64_3 &v) noexcept;

  v_f64_3 xzy(const v_f64_3 &v) noexcept;

  v_f64_3 xzz(const v_f64_3 &v) noexcept;

  v_f64_3 yxx(const v_f64_3 &v) noexcept;

  v_f64_3 yxy(const v_f64_3 &v) noexcept;

  v_f64_3 yxz(const v_f64_3 &v) noexcept;

  v_f64_3 yyx(const v_f64_3 &v) noexcept;

  v_f64_3 yyy(const v_f64_3 &v) noexcept;

  v_f64_3 yyz(const v_f64_3 &v) noexcept;

  v_f64_3 yzx(const v_f64_3 &v) noexcept;

  v_f64_3 yzy(const v_f64_3 &v) noexcept;

  v_f64_3 yzz(const v_f64_3 &v) noexcept;

  v_f64_3 zxx(const v_f64_3 &v) noexcept;

  v_f64_3 zxy(const v_f64_3 &v) noexcept;

  v_f64_3 zxz(const v_f64_3 &v) noexcept;

  v_f64_3 zyx(const v_f64_3 &v) noexcept;

  v_f64_3 zyy(const v_f64_3 &v) noexcept;

  v_f64_3 zyz(const v_f64_3 &v) noexcept;

  v_f64_3 zzx(const v_f64_3 &v) noexcept;

  v_f64_3 zzy(const v_f64_3 &v) noexcept;

  v_f64_3 zzz(const v_f64_3 &v) noexcept;
}
