#pragma once

#include "type.h"

namespace vectorization {
  // The functions take the aos vector of each lane as one vector: results per vector are soa vectors (one value per
  // lane), results that are vectors again are v_f32_4x8.

  // The dot product of each lane's vectors, over all four components
  v_f32_4x8::SOAVectorType dot(const v_f32_4x8 &a, const v_f32_4x8 &b) noexcept;
  // The dot product of each lane's vector with the one vector
  v_f32_4x8::SOAVectorType dot(const v_f32_4x8 &a, const v_f32_4x8::AOSVectorType &b) noexcept;

  v_f32_4x8::SOAVectorType length(const v_f32_4x8 &v) noexcept;
  v_f32_4x8::SOAVectorType rlength(const v_f32_4x8 &v) noexcept;
  v_f32_4x8::SOAVectorType distance(const v_f32_4x8 &a, const v_f32_4x8 &b) noexcept;

  // The lanes' vectors scaled to the length 1
  v_f32_4x8 normalize(const v_f32_4x8 &v) noexcept;

  // incident - 2 * dot(normal, incident) * normal, per lane
  v_f32_4x8 reflect(const v_f32_4x8 &incident, const v_f32_4x8 &normal) noexcept;
  v_f32_4x8 reflect(const v_f32_4x8 &incident, const v_f32_4x8 &normal, const v_f32_4x8::SOAVectorType &NdotI) noexcept;

  // a * b + c per component
  v_f32_4x8 multiplyAdd(const v_f32_4x8 &a, const v_f32_4x8 &b, const v_f32_4x8 &c) noexcept;
  // a * b + c with each lane's scale b
  v_f32_4x8 multiplyAdd(const v_f32_4x8 &a, const v_f32_4x8::SOAVectorType &b, const v_f32_4x8 &c) noexcept;

  // a + (b - a) * factor per component
  v_f32_4x8 mix(const v_f32_4x8 &a, const v_f32_4x8 &b, const v_f32_4x8 &factor) noexcept;
  // a + (b - a) * factor with each lane's factor
  v_f32_4x8 mix(const v_f32_4x8 &a, const v_f32_4x8 &b, const v_f32_4x8::SOAVectorType &factor) noexcept;
}
