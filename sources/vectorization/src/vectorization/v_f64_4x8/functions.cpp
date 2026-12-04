#include "vectorization/v_f64_4x8.h"

#include "vectorization/v_f64_8/functions.h"
#include "vectorization/v_f64_8/operators.h"

namespace vectorization {
  v_f64_4x8::SOAVectorType dot(const v_f64_4x8 &a, const v_f64_4x8 &b) noexcept {
    return multiplyAdd(a.soaX, b.soaX, multiplyAdd(a.soaY, b.soaY, multiplyAdd(a.soaZ, b.soaZ, a.soaW * b.soaW)));
  }

  v_f64_4x8::SOAVectorType dot(const v_f64_4x8 &a, const v_f64_4x8::AOSVectorType &b) noexcept {
    return dot(a, v_f64_4x8(b));
  }

  v_f64_4x8::SOAVectorType length(const v_f64_4x8 &v) noexcept {
    return sqrt(dot(v, v));
  }

  v_f64_4x8::SOAVectorType rlength(const v_f64_4x8 &v) noexcept {
    return rsqrt(dot(v, v));
  }

  v_f64_4x8::SOAVectorType distance(const v_f64_4x8 &a, const v_f64_4x8 &b) noexcept {
    return length(a - b);
  }

  v_f64_4x8 normalize(const v_f64_4x8 &v) noexcept {
    return v / length(v);
  }

  v_f64_4x8 reflect(const v_f64_4x8 &incident, const v_f64_4x8 &normal) noexcept {
    return reflect(incident, normal, dot(normal, incident));
  }

  v_f64_4x8
  reflect(const v_f64_4x8 &incident, const v_f64_4x8 &normal, const v_f64_4x8::SOAVectorType &NdotI) noexcept {
    const auto twice = NdotI + NdotI;
    return v_f64_4x8(
        negativeMultiplyAdd(normal.soaX, twice, incident.soaX), negativeMultiplyAdd(normal.soaY, twice, incident.soaY),
        negativeMultiplyAdd(normal.soaZ, twice, incident.soaZ), negativeMultiplyAdd(normal.soaW, twice, incident.soaW)
    );
  }

  v_f64_4x8 multiplyAdd(const v_f64_4x8 &a, const v_f64_4x8 &b, const v_f64_4x8 &c) noexcept {
    return v_f64_4x8(
        multiplyAdd(a.soaX, b.soaX, c.soaX), multiplyAdd(a.soaY, b.soaY, c.soaY), multiplyAdd(a.soaZ, b.soaZ, c.soaZ),
        multiplyAdd(a.soaW, b.soaW, c.soaW)
    );
  }

  v_f64_4x8 multiplyAdd(const v_f64_4x8 &a, const v_f64_4x8::SOAVectorType &b, const v_f64_4x8 &c) noexcept {
    return v_f64_4x8(
        multiplyAdd(a.soaX, b, c.soaX), multiplyAdd(a.soaY, b, c.soaY), multiplyAdd(a.soaZ, b, c.soaZ),
        multiplyAdd(a.soaW, b, c.soaW)
    );
  }

  v_f64_4x8 mix(const v_f64_4x8 &a, const v_f64_4x8 &b, const v_f64_4x8 &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }

  v_f64_4x8 mix(const v_f64_4x8 &a, const v_f64_4x8 &b, const v_f64_4x8::SOAVectorType &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }
}
