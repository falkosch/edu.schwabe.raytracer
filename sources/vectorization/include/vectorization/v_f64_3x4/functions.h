#pragma once

#include "type.h"

namespace vectorization {
  // The functions take the aos vector of each lane as one vector: results per vector are soa vectors (one value per
  // lane), results that are vectors again are v_f64_3x4.

  // The dot product of each lane's vectors
  v_f64_3x4::SOAVectorType dot(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept;
  // The dot product of each lane's vector with the one vector
  v_f64_3x4::SOAVectorType dot(const v_f64_3x4 &a, const v_f64_3x4::AOSVectorType &b) noexcept;

  v_f64_3x4::SOAVectorType length(const v_f64_3x4 &v) noexcept;
  v_f64_3x4::SOAVectorType rlength(const v_f64_3x4 &v) noexcept;
  v_f64_3x4::SOAVectorType distance(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept;

  // The lanes' vectors scaled to the length 1
  v_f64_3x4 normalize(const v_f64_3x4 &v) noexcept;

  v_f64_3x4 cross(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept;

  // incident - 2 * dot(normal, incident) * normal, per lane
  v_f64_3x4 reflect(const v_f64_3x4 &incident, const v_f64_3x4 &normal) noexcept;
  v_f64_3x4 reflect(const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &NdotI) noexcept;

  // Each lane's incident direction refracted at its normal by Snell's law, with the lane's ratio of the refraction
  // indices eta: eta * incident - (eta * NdotI + sqrt(1 - eta^2 * (1 - NdotI^2))) * normal. A lane that reflects
  // totally gets the zero vector.
  v_f64_3x4
  refractEta(const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &eta) noexcept;
  v_f64_3x4 refractEta(
      const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &NdotI,
      const v_f64_3x4::SOAVectorType &eta
  ) noexcept;

  // a * b + c per component
  v_f64_3x4 multiplyAdd(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4 &c) noexcept;
  // a * b + c with each lane's scale b
  v_f64_3x4 multiplyAdd(const v_f64_3x4 &a, const v_f64_3x4::SOAVectorType &b, const v_f64_3x4 &c) noexcept;

  // a + (b - a) * factor per component
  v_f64_3x4 mix(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4 &factor) noexcept;
  // a + (b - a) * factor with each lane's factor
  v_f64_3x4 mix(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4::SOAVectorType &factor) noexcept;
}
