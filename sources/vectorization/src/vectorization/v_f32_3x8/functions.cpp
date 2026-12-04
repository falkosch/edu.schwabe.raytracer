#include "vectorization/v_f32_3x8.h"

#include "vectorization/v_f32_8/constants.h"
#include "vectorization/v_f32_8/functions.h"
#include "vectorization/v_f32_8/operators.h"
#include "vectorization/v_f32_8/selects.h"

namespace vectorization {
  v_f32_3x8::SOAVectorType dot(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return multiplyAdd(a.soaX, b.soaX, multiplyAdd(a.soaY, b.soaY, a.soaZ * b.soaZ));
  }

  v_f32_3x8::SOAVectorType dot(const v_f32_3x8 &a, const v_f32_3x8::AOSVectorType &b) noexcept {
    return dot(a, v_f32_3x8(b));
  }

  v_f32_3x8::SOAVectorType length(const v_f32_3x8 &v) noexcept {
    return sqrt(dot(v, v));
  }

  v_f32_3x8::SOAVectorType rlength(const v_f32_3x8 &v) noexcept {
    return rsqrt(dot(v, v));
  }

  v_f32_3x8::SOAVectorType distance(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return length(a - b);
  }

  v_f32_3x8 normalize(const v_f32_3x8 &v) noexcept {
    return v / length(v);
  }

  v_f32_3x8 cross(const v_f32_3x8 &a, const v_f32_3x8 &b) noexcept {
    return v_f32_3x8(
        multiplySub(a.soaY, b.soaZ, a.soaZ * b.soaY), multiplySub(a.soaZ, b.soaX, a.soaX * b.soaZ),
        multiplySub(a.soaX, b.soaY, a.soaY * b.soaX)
    );
  }

  v_f32_3x8 reflect(const v_f32_3x8 &incident, const v_f32_3x8 &normal) noexcept {
    return reflect(incident, normal, dot(normal, incident));
  }

  v_f32_3x8 reflect(
      const v_f32_3x8 &incident, const v_f32_3x8 &normal, const v_f32_3x8::SOAVectorType &NdotI
  ) noexcept {
    const auto twice = NdotI + NdotI;
    return v_f32_3x8(
        negativeMultiplyAdd(normal.soaX, twice, incident.soaX), negativeMultiplyAdd(normal.soaY, twice, incident.soaY),
        negativeMultiplyAdd(normal.soaZ, twice, incident.soaZ)
    );
  }

  v_f32_3x8 refractEta(
      const v_f32_3x8 &incident, const v_f32_3x8 &normal, const v_f32_3x8::SOAVectorType &eta
  ) noexcept {
    return refractEta(incident, normal, dot(normal, incident), eta);
  }

  v_f32_3x8 refractEta(
      const v_f32_3x8 &incident, const v_f32_3x8 &normal, const v_f32_3x8::SOAVectorType &NdotI,
      const v_f32_3x8::SOAVectorType &eta
  ) noexcept {
    using SOAVectorType = v_f32_3x8::SOAVectorType;
    // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
    const auto etaNdotI = eta * NdotI;
    const auto sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
    const auto cosSqrPhiT = One<SOAVectorType>() - sinSqrPhiT;
    // a negative square of the cosine is a total internal reflection
    const auto zero = Zero<SOAVectorType>();
    const auto reflectsTotally = cosSqrPhiT < zero;
    const auto alongNormal = etaNdotI + sqrt(max(cosSqrPhiT, zero));
    const auto refracted = v_f32_3x8(
        multiplySub(eta, incident.soaX, alongNormal * normal.soaX),
        multiplySub(eta, incident.soaY, alongNormal * normal.soaY),
        multiplySub(eta, incident.soaZ, alongNormal * normal.soaZ)
    );
    return select(reflectsTotally, Zero<v_f32_3x8>(), refracted);
  }

  v_f32_3x8 multiplyAdd(const v_f32_3x8 &a, const v_f32_3x8 &b, const v_f32_3x8 &c) noexcept {
    return v_f32_3x8(
        multiplyAdd(a.soaX, b.soaX, c.soaX), multiplyAdd(a.soaY, b.soaY, c.soaY), multiplyAdd(a.soaZ, b.soaZ, c.soaZ)
    );
  }

  v_f32_3x8 multiplyAdd(const v_f32_3x8 &a, const v_f32_3x8::SOAVectorType &b, const v_f32_3x8 &c) noexcept {
    return v_f32_3x8(multiplyAdd(a.soaX, b, c.soaX), multiplyAdd(a.soaY, b, c.soaY), multiplyAdd(a.soaZ, b, c.soaZ));
  }

  v_f32_3x8 mix(const v_f32_3x8 &a, const v_f32_3x8 &b, const v_f32_3x8 &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }

  v_f32_3x8 mix(const v_f32_3x8 &a, const v_f32_3x8 &b, const v_f32_3x8::SOAVectorType &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }
}
