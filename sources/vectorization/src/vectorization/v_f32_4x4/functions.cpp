#include "vectorization/v_f32_4x4.h"

#include "vectorization/v_f32_4/functions.h"
#include "vectorization/v_f32_4/operators.h"
#include "vectorization/v_f32_4/swizzled_blends.h"

namespace vectorization {
  v_f32_4x4 transpose(const v_f32_4x4 &m) noexcept {
    // adapted from glm::detail::sse_transpose_ps
    // http://glm.g-truc.net/
    const auto t0 = xy_xy(m.soaX, m.soaY);
    const auto t2 = zw_zw(m.soaX, m.soaY);
    const auto t1 = xy_xy(m.soaZ, m.soaW);
    const auto t3 = zw_zw(m.soaZ, m.soaW);
    return v_f32_4x4(xz_xz(t0, t1), yw_yw(t0, t1), xz_xz(t2, t3), yw_yw(t2, t3));
  }

  v_f32_4x4::SOAVectorType dot(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return multiplyAdd(
        a.soaX, b.soaX, multiplyAdd(a.soaY, b.soaY, multiplyAdd(a.soaZ, b.soaZ, a.soaW * b.soaW))
    );
  }

  v_f32_4x4::SOAVectorType length(const v_f32_4x4 &v) noexcept {
    return sqrt(dot(v, v));
  }

  v_f32_4x4::SOAVectorType rlength(const v_f32_4x4 &v) noexcept {
    return rsqrt(dot(v, v));
  }

  v_f32_4x4::SOAVectorType distance(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept {
    return length(a - b);
  }

  v_f32_4x4 normalize(const v_f32_4x4 &v) noexcept {
    const auto scale = reciprocal(length(v));
    return v_f32_4x4(v.soaX * scale, v.soaY * scale, v.soaZ * scale, v.soaW * scale);
  }

  v_f32_4x4 reflect(const v_f32_4x4 &incident, const v_f32_4x4 &normal) noexcept {
    const auto NdotI = dot(normal, incident);
    const auto twice = NdotI + NdotI;
    return v_f32_4x4(
        negativeMultiplyAdd(normal.soaX, twice, incident.soaX), negativeMultiplyAdd(normal.soaY, twice, incident.soaY),
        negativeMultiplyAdd(normal.soaZ, twice, incident.soaZ), negativeMultiplyAdd(normal.soaW, twice, incident.soaW)
    );
  }

  v_f32_4x4 multiplyAdd(const v_f32_4x4 &a, const v_f32_4x4 &b, const v_f32_4x4 &c) noexcept {
    return v_f32_4x4(
        multiplyAdd(a.soaX, b.soaX, c.soaX), multiplyAdd(a.soaY, b.soaY, c.soaY), multiplyAdd(a.soaZ, b.soaZ, c.soaZ),
        multiplyAdd(a.soaW, b.soaW, c.soaW)
    );
  }

  v_f32_4x4 mix(const v_f32_4x4 &a, const v_f32_4x4 &b, const v_f32_4x4 &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }
}
