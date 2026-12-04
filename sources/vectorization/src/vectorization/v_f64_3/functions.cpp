#include "vectorization/v_f64_3/functions.h"

#include "vectorization/v_f64_3/accessors.h"
#include "vectorization/v_f64_3/constants.h"
#include "vectorization/v_f64_3/operators.h"
#include "vectorization/v_f64_3/swizzles.h"

#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/type.h"

#include "vectorization/v_i64_3/accessors.h"

#include <cassert>

// The horizontal functions are the "3" variants of v_f64_4, which read only x, y and z; the lane-wise ones leave
// whatever the fourth lane holds in the fourth lane.
namespace vectorization {
  v_f64_3 min(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return min(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 minv(const v_f64_3 &v) noexcept {
    return min3v(v_f64_4(v.components)).components;
  }

  v_f64_3::ValueType min(const v_f64_3 &v) noexcept {
    return x(minv(v));
  }

  v_f64_3 max(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return max(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 maxv(const v_f64_3 &v) noexcept {
    return max3v(v_f64_4(v.components)).components;
  }

  v_f64_3::ValueType max(const v_f64_3 &v) noexcept {
    return x(maxv(v));
  }

  v_f64_3 horizontalSumv(const v_f64_3 &v) noexcept {
    return horizontalSum3v(v_f64_4(v.components)).components;
  }

  v_f64_3::ValueType horizontalSum(const v_f64_3 &v) noexcept {
    return x(horizontalSumv(v));
  }

  v_f64_3 dotv(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return dot3v(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3::ValueType dot(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return x(dotv(a, b));
  }

  v_f64_3 lengthv(const v_f64_3 &v) noexcept {
    return sqrt(dotv(v, v));
  }

  v_f64_3::ValueType length(const v_f64_3 &v) noexcept {
    return x(lengthv(v));
  }

  v_f64_3 rlengthv(const v_f64_3 &v) noexcept {
    return rsqrt(dotv(v, v));
  }

  v_f64_3::ValueType rlength(const v_f64_3 &v) noexcept {
    return x(rlengthv(v));
  }

  v_f64_3 normalize(const v_f64_3 &v) noexcept {
    assert(dot(v, v) > Zero<v_f64_3::ValueType>() && "normalize of zero-length vector");
#ifdef VECTORIZATION_APPROXIMATIONS
    return v * rlengthv(v);
#else
    return v / lengthv(v);
#endif
  }

  v_f64_3 distancev(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return lengthv(b - a);
  }

  v_f64_3::ValueType distance(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return x(distancev(a, b));
  }

  v_f64_3 reflect(const v_f64_3 &incident, const v_f64_3 &normal) noexcept {
    return reflect(incident, normal, dotv(normal, incident));
  }

  v_f64_3 reflect(const v_f64_3 &incident, const v_f64_3 &normal, const v_f64_3 &NdotI) noexcept {
    return negativeMultiplyAdd(normal, NdotI + NdotI, incident);
  }

  v_f64_3
  refractEta(const v_f64_3 &incident, const v_f64_3 &normal, const v_f64_3 &NdotI, const v_f64_3 &eta) noexcept {
    // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
    const v_f64_3 etaNdotI = eta * NdotI;
    const v_f64_3 sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
    const v_f64_3 cosSqrPhiT = One<v_f64_3>() - sinSqrPhiT;

    if (isNegative(cosSqrPhiT)) {
      // Total internal reflection
      return Zero<v_f64_3>();
    }

    return multiplySub(eta, incident, (etaNdotI + sqrt(cosSqrPhiT)) * normal);
  }

  v_f64_3 refractEta(const v_f64_3 &incident, const v_f64_3 &normal, const v_f64_3 &eta) noexcept {
    return refractEta(incident, normal, dotv(normal, incident), eta);
  }

  v_f64_3 refract(const v_f64_3 &incident, const v_f64_3 &normal, const v_f64_3 &eta) noexcept {
    return refract(incident, normal, dotv(normal, incident), eta);
  }

  v_f64_3 refract(const v_f64_3 &incident, const v_f64_3 &normal, const v_f64_3 &NdotI, const v_f64_3 &eta) noexcept {
    if (isNegative(NdotI)) {
      return refractEta(incident, normal, NdotI, xxx(eta));
    }
    return refractEta(incident, -normal, -NdotI, yyy(eta));
  }

  v_f64_3 refract(
      const v_f64_3::VectorBoolType &cullingOrientation, const v_f64_3 &incident, const v_f64_3 &normal,
      const v_f64_3 &eta
  ) noexcept {
    return refract(cullingOrientation, incident, normal, dotv(normal, incident), eta);
  }

  v_f64_3 refract(
      const v_f64_3::VectorBoolType &cullingOrientation, const v_f64_3 &incident, const v_f64_3 &normal,
      const v_f64_3 &NdotI, const v_f64_3 &eta
  ) noexcept {
    if (x(cullingOrientation)) // => NdotI < 0
    {
      return refractEta(incident, normal, NdotI, xxx(eta));
    }
    if (y(cullingOrientation)) // => NdotI > 0
    {
      return refractEta(incident, -normal, -NdotI, yyy(eta));
    }
    // cullingOrientation is zero => "no culling" set => no implicit ray-orientation set
    return refract(incident, normal, NdotI, eta);
  }

  v_f64_3 mix(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &factor) noexcept {
    return mix(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(factor.components)).components;
  }

  v_f64_3 mix(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3::ValueType factor) noexcept {
    return mix(v_f64_4(a.components), v_f64_4(b.components), factor).components;
  }

  v_f64_3 multiplyAdd(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return multiplyAdd(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3 multiplySub(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return multiplySub(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3 multiplyAddSub(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return multiplyAddSub(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3 multiplySubAdd(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return multiplySubAdd(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3 negativeMultiplyAdd(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return negativeMultiplyAdd(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3 negativeMultiplySub(const v_f64_3 &a, const v_f64_3 &b, const v_f64_3 &c) noexcept {
    return negativeMultiplySub(v_f64_4(a.components), v_f64_4(b.components), v_f64_4(c.components)).components;
  }

  v_f64_3::BoolType isNegative(const v_f64_3 &v) noexcept {
    return isNegative(v_f64_4(v.components))
           & static_cast<v_f64_3::BoolType>(VectorBits::X | VectorBits::Y | VectorBits::Z);
  }

  v_f64_3::VectorBoolType isNaN(const v_f64_3 &v) noexcept {
    return isNaN(v_f64_4(v.components)).components;
  }

  v_f64_3::VectorBoolType isNaN(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return isNaN(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 addSubtract(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return addSubtract(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 sqr(const v_f64_3 &v) noexcept {
    return sqr(v_f64_4(v.components)).components;
  }

  v_f64_3 sqrt(const v_f64_3 &v) noexcept {
    return sqrt(v_f64_4(v.components)).components;
  }

  v_f64_3 reciprocal(const v_f64_3 &v) noexcept {
    return reciprocal(v_f64_4(v.components)).components;
  }

  v_f64_3 rsqrt(const v_f64_3 &v) noexcept {
    return rsqrt(v_f64_4(v.components)).components;
  }

  v_f64_3 ceil(const v_f64_3 &v) noexcept {
    return ceil(v_f64_4(v.components)).components;
  }

  v_f64_3 floor(const v_f64_3 &v) noexcept {
    return floor(v_f64_4(v.components)).components;
  }

  v_f64_3 round(const v_f64_3 &v) noexcept {
    return round(v_f64_4(v.components)).components;
  }

  v_f64_3 fract(const v_f64_3 &v) noexcept {
    return fract(v_f64_4(v.components)).components;
  }

  v_f64_3 modulo(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return modulo(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 abs(const v_f64_3 &v) noexcept {
    return abs(v_f64_4(v.components)).components;
  }

  v_f64_3 clamp(const v_f64_3 &v, const v_f64_3 &lower, const v_f64_3 &upper) noexcept {
    return clamp(v_f64_4(v.components), v_f64_4(lower.components), v_f64_4(upper.components)).components;
  }

  v_f64_3 cross(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return cross3(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  ASizeT argmin(const v_f64_3 &v) noexcept {
    return argmin3(v_f64_4(v.components));
  }

  ASizeT argmax(const v_f64_3 &v) noexcept {
    return argmax3(v_f64_4(v.components));
  }

  bool anyTrue(const v_f64_3 &v) noexcept {
    return anyTrue3(v_f64_4(v.components));
  }

  bool anyFalse(const v_f64_3 &v) noexcept {
    return anyFalse3(v_f64_4(v.components));
  }

  bool allTrue(const v_f64_3 &v) noexcept {
    return allTrue3(v_f64_4(v.components));
  }

  bool allFalse(const v_f64_3 &v) noexcept {
    return allFalse3(v_f64_4(v.components));
  }
}
