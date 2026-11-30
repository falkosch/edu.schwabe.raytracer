#pragma once

#include "type.h"

namespace vectorization {
  v_f32_4x4 transpose(const v_f32_4x4 &m) noexcept;

  // The functions below take the aos vector of each lane as one vector, as v_f32_3x8's do: results per vector are
  // soa vectors (one value per lane), results that are vectors again are v_f32_4x4. A scale per lane is a v_f32_4x4
  // of the scale in every soa vector, since the soa and the aos vector type are the same here.

  // The dot product of each lane's vectors, over all four components
  v_f32_4x4::SOAVectorType dot(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;

  v_f32_4x4::SOAVectorType length(const v_f32_4x4 &v) noexcept;
  v_f32_4x4::SOAVectorType rlength(const v_f32_4x4 &v) noexcept;
  v_f32_4x4::SOAVectorType distance(const v_f32_4x4 &a, const v_f32_4x4 &b) noexcept;

  // The lanes' vectors scaled to the length 1
  v_f32_4x4 normalize(const v_f32_4x4 &v) noexcept;

  // incident - 2 * dot(normal, incident) * normal, per lane
  v_f32_4x4 reflect(const v_f32_4x4 &incident, const v_f32_4x4 &normal) noexcept;

  // a * b + c per component
  v_f32_4x4 multiplyAdd(const v_f32_4x4 &a, const v_f32_4x4 &b, const v_f32_4x4 &c) noexcept;

  // a + (b - a) * factor per component
  v_f32_4x4 mix(const v_f32_4x4 &a, const v_f32_4x4 &b, const v_f32_4x4 &factor) noexcept;
}
