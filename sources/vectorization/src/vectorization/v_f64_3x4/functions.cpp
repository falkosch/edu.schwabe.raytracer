#include "vectorization/v_f64_3x4.h"

#include "vectorization/v_f64_4/constants.h"
#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/selects.h"

namespace vectorization {
  v_f64_3x4::SOAVectorType dot(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept {
    return multiplyAdd(a.soaX, b.soaX, multiplyAdd(a.soaY, b.soaY, a.soaZ * b.soaZ));
  }

  v_f64_3x4::SOAVectorType dot(const v_f64_3x4 &a, const v_f64_3x4::AOSVectorType &b) noexcept {
    return dot(a, v_f64_3x4(b));
  }

  v_f64_3x4::SOAVectorType length(const v_f64_3x4 &v) noexcept {
    return sqrt(dot(v, v));
  }

  v_f64_3x4::SOAVectorType rlength(const v_f64_3x4 &v) noexcept {
    return rsqrt(dot(v, v));
  }

  v_f64_3x4::SOAVectorType distance(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept {
    return length(a - b);
  }

  v_f64_3x4 normalize(const v_f64_3x4 &v) noexcept {
    return v / length(v);
  }

  v_f64_3x4 cross(const v_f64_3x4 &a, const v_f64_3x4 &b) noexcept {
    return v_f64_3x4(
        multiplySub(a.soaY, b.soaZ, a.soaZ * b.soaY), multiplySub(a.soaZ, b.soaX, a.soaX * b.soaZ),
        multiplySub(a.soaX, b.soaY, a.soaY * b.soaX)
    );
  }

  v_f64_3x4 reflect(const v_f64_3x4 &incident, const v_f64_3x4 &normal) noexcept {
    return reflect(incident, normal, dot(normal, incident));
  }

  v_f64_3x4
  reflect(const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &NdotI) noexcept {
    const auto twice = NdotI + NdotI;
    return v_f64_3x4(
        negativeMultiplyAdd(normal.soaX, twice, incident.soaX), negativeMultiplyAdd(normal.soaY, twice, incident.soaY),
        negativeMultiplyAdd(normal.soaZ, twice, incident.soaZ)
    );
  }

  v_f64_3x4
  refractEta(const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &eta) noexcept {
    return refractEta(incident, normal, dot(normal, incident), eta);
  }

  v_f64_3x4 refractEta(
      const v_f64_3x4 &incident, const v_f64_3x4 &normal, const v_f64_3x4::SOAVectorType &NdotI,
      const v_f64_3x4::SOAVectorType &eta
  ) noexcept {
    using SOAVectorType = v_f64_3x4::SOAVectorType;
    // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
    const auto etaNdotI = eta * NdotI;
    const auto sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
    const auto cosSqrPhiT = One<SOAVectorType>() - sinSqrPhiT;
    // a negative square of the cosine is a total internal reflection
    const auto zero = Zero<SOAVectorType>();
    const auto reflectsTotally = cosSqrPhiT < zero;
    const auto alongNormal = etaNdotI + sqrt(max(cosSqrPhiT, zero));
    const auto refracted = v_f64_3x4(
        multiplySub(eta, incident.soaX, alongNormal * normal.soaX),
        multiplySub(eta, incident.soaY, alongNormal * normal.soaY),
        multiplySub(eta, incident.soaZ, alongNormal * normal.soaZ)
    );
    return select(reflectsTotally, Zero<v_f64_3x4>(), refracted);
  }

  v_f64_3x4 multiplyAdd(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4 &c) noexcept {
    return v_f64_3x4(
        multiplyAdd(a.soaX, b.soaX, c.soaX), multiplyAdd(a.soaY, b.soaY, c.soaY), multiplyAdd(a.soaZ, b.soaZ, c.soaZ)
    );
  }

  v_f64_3x4 multiplyAdd(const v_f64_3x4 &a, const v_f64_3x4::SOAVectorType &b, const v_f64_3x4 &c) noexcept {
    return v_f64_3x4(multiplyAdd(a.soaX, b, c.soaX), multiplyAdd(a.soaY, b, c.soaY), multiplyAdd(a.soaZ, b, c.soaZ));
  }

  v_f64_3x4 mix(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4 &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }

  v_f64_3x4 mix(const v_f64_3x4 &a, const v_f64_3x4 &b, const v_f64_3x4::SOAVectorType &factor) noexcept {
    return multiplyAdd(b - a, factor, a);
  }
}
