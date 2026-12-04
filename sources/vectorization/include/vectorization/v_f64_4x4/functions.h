#pragma once

#include "type.h"

namespace vectorization {
  v_f64_4x4 transpose(const v_f64_4x4 &m) noexcept;

  // The functions below take the aos vector of each lane as one vector, as v_f32_3x8's do: results per vector are
  // soa vectors (one value per lane), results that are vectors again are v_f64_4x4. The soa and the aos vector type
  // are the same here: a scale or factor per lane is a soa vector, the one vector of dot(a, b) an aos vector.

  // The dot product of each lane's vectors, over all four components
  v_f64_4x4::SOAVectorType dot(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;
  // The dot product of each lane's vector with the one vector
  v_f64_4x4::SOAVectorType dot(const v_f64_4x4 &a, const v_f64_4x4::AOSVectorType &b) noexcept;

  v_f64_4x4::SOAVectorType length(const v_f64_4x4 &v) noexcept;
  v_f64_4x4::SOAVectorType rlength(const v_f64_4x4 &v) noexcept;
  v_f64_4x4::SOAVectorType distance(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  // The lanes' vectors scaled to the length 1
  v_f64_4x4 normalize(const v_f64_4x4 &v) noexcept;

  // incident - 2 * dot(normal, incident) * normal, per lane
  v_f64_4x4 reflect(const v_f64_4x4 &incident, const v_f64_4x4 &normal) noexcept;
  v_f64_4x4 reflect(const v_f64_4x4 &incident, const v_f64_4x4 &normal, const v_f64_4x4::SOAVectorType &NdotI) noexcept;

  // a * b + c per component
  v_f64_4x4 multiplyAdd(const v_f64_4x4 &a, const v_f64_4x4 &b, const v_f64_4x4 &c) noexcept;
  // a * b + c with each lane's scale b
  v_f64_4x4 multiplyAdd(const v_f64_4x4 &a, const v_f64_4x4::SOAVectorType &b, const v_f64_4x4 &c) noexcept;

  // a + (b - a) * factor per component
  v_f64_4x4 mix(const v_f64_4x4 &a, const v_f64_4x4 &b, const v_f64_4x4 &factor) noexcept;
  // a + (b - a) * factor with each lane's factor
  v_f64_4x4 mix(const v_f64_4x4 &a, const v_f64_4x4 &b, const v_f64_4x4::SOAVectorType &factor) noexcept;
}
