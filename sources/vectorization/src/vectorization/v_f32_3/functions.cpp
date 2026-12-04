#include "vectorization/v_f32_3/functions.h"

#include "vectorization/v_f32_3/accessors.h"
#include "vectorization/v_f32_3/constants.h"
#include "vectorization/v_f32_3/operators.h"
#include "vectorization/v_f32_3/swizzles.h"

#include "vectorization/v_f32_4/functions.h"
#include "vectorization/v_f32_4/type.h"

#include "vectorization/v_i32_3/accessors.h"

#include "vectorization/functions/abs.h"
#include "vectorization/functions/add_subtract.h"
#include "vectorization/functions/broadcast.h"
#include "vectorization/functions/ceil.h"
#include "vectorization/functions/clamp.h"
#include "vectorization/functions/floor.h"
#include "vectorization/functions/fract.h"
#include "vectorization/functions/is_nan.h"
#include "vectorization/functions/max.h"
#include "vectorization/functions/min.h"
#include "vectorization/functions/mix.h"
#include "vectorization/functions/modulo.h"
#include "vectorization/functions/movemask.h"
#include "vectorization/functions/multiply_add.h"
#include "vectorization/functions/multiply_add_sub.h"
#include "vectorization/functions/multiply_sub.h"
#include "vectorization/functions/multiply_sub_add.h"
#include "vectorization/functions/negative_multiply_add.h"
#include "vectorization/functions/negative_multiply_sub.h"
#include "vectorization/functions/reciprocal.h"
#include "vectorization/functions/round.h"
#include "vectorization/functions/rsqrt.h"
#include "vectorization/functions/sqr.h"
#include "vectorization/functions/sqrt.h"

#include <cassert>

// The horizontal functions are the "3" variants of v_f32_4, which read only x, y and z; the lane-wise ones leave
// whatever the fourth lane holds in the fourth lane.
namespace vectorization {
  v_f32_3 min(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return min(a.components, b.components);
  }

  v_f32_3 minv(const v_f32_3 &v) noexcept {
    return min3v(v_f32_4(v.components)).components;
  }

  v_f32_3::ValueType min(const v_f32_3 &v) noexcept {
    return x(minv(v));
  }

  v_f32_3 max(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return max(a.components, b.components);
  }

  v_f32_3 maxv(const v_f32_3 &v) noexcept {
    return max3v(v_f32_4(v.components)).components;
  }

  v_f32_3::ValueType max(const v_f32_3 &v) noexcept {
    return x(maxv(v));
  }

  v_f32_3 horizontalSumv(const v_f32_3 &v) noexcept {
    return horizontalSum3v(v_f32_4(v.components)).components;
  }

  v_f32_3::ValueType horizontalSum(const v_f32_3 &v) noexcept {
    return x(horizontalSumv(v));
  }

  v_f32_3 dotv(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return dot3v(v_f32_4(a.components), v_f32_4(b.components)).components;
  }

  v_f32_3::ValueType dot(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return x(dotv(a, b));
  }

  v_f32_3 lengthv(const v_f32_3 &v) noexcept {
    return sqrt(dotv(v, v));
  }

  v_f32_3::ValueType length(const v_f32_3 &v) noexcept {
    return x(lengthv(v));
  }

  v_f32_3 rlengthv(const v_f32_3 &v) noexcept {
    return rsqrt(dotv(v, v));
  }

  v_f32_3::ValueType rlength(const v_f32_3 &v) noexcept {
    return x(rlengthv(v));
  }

  v_f32_3 normalize(const v_f32_3 &v) noexcept {
    assert(dot(v, v) > Zero<v_f32_3::ValueType>() && "normalize of zero-length vector");
#ifdef VECTORIZATION_APPROXIMATIONS
    return v * rlengthv(v);
#else
    return v / lengthv(v);
#endif
  }

  v_f32_3 distancev(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return lengthv(b - a);
  }

  v_f32_3::ValueType distance(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return x(distancev(a, b));
  }

  v_f32_3 reflect(const v_f32_3 &incident, const v_f32_3 &normal) noexcept {
    return reflect(incident, normal, dotv(normal, incident));
  }

  v_f32_3 reflect(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI) noexcept {
    return negativeMultiplyAdd(normal, NdotI + NdotI, incident);
  }

  v_f32_3
  refractEta(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI, const v_f32_3 &eta) noexcept {
    // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
    const v_f32_3 etaNdotI = eta * NdotI;
    const v_f32_3 sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
    const v_f32_3 cosSqrPhiT = One<v_f32_3>() - sinSqrPhiT;

    if (isNegative(cosSqrPhiT)) {
      // Total internal reflection
      return Zero<v_f32_3>();
    }

    return multiplySub(eta, incident, (etaNdotI + sqrt(cosSqrPhiT)) * normal);
  }

  v_f32_3 refractEta(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &eta) noexcept {
    return refractEta(incident, normal, dotv(normal, incident), eta);
  }

  v_f32_3 refract(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &eta) noexcept {
    return refract(incident, normal, dotv(normal, incident), eta);
  }

  v_f32_3 refract(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI, const v_f32_3 &eta) noexcept {
    if (isNegative(NdotI)) {
      return refractEta(incident, normal, NdotI, xxx(eta));
    }
    return refractEta(incident, -normal, -NdotI, yyy(eta));
  }

  v_f32_3 refract(
      const v_f32_3::VectorBoolType &cullingOrientation, const v_f32_3 &incident, const v_f32_3 &normal,
      const v_f32_3 &eta
  ) noexcept {
    return refract(cullingOrientation, incident, normal, dotv(normal, incident), eta);
  }

  v_f32_3 refract(
      const v_f32_3::VectorBoolType &cullingOrientation, const v_f32_3 &incident, const v_f32_3 &normal,
      const v_f32_3 &NdotI, const v_f32_3 &eta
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

  v_f32_3 mix(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &factor) noexcept {
    return mix(a.components, b.components, factor.components);
  }

  v_f32_3 mix(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3::ValueType factor) noexcept {
    return mix(a.components, b.components, broadcast(factor));
  }

  v_f32_3 multiplyAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::multiplyAdd(a.components, b.components, c.components);
  }

  v_f32_3 multiplySub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::multiplySub(a.components, b.components, c.components);
  }

  v_f32_3 multiplyAddSub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::multiplyAddSub(a.components, b.components, c.components);
  }

  v_f32_3 multiplySubAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::multiplySubAdd(a.components, b.components, c.components);
  }

  v_f32_3 negativeMultiplyAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::negativeMultiplyAdd(a.components, b.components, c.components);
  }

  v_f32_3 negativeMultiplySub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept {
    return vectorization::negativeMultiplySub(a.components, b.components, c.components);
  }

  v_f32_3::BoolType isNegative(const v_f32_3 &v) noexcept {
    return movemask(v.components) & static_cast<v_f32_3::BoolType>(VectorBits::X | VectorBits::Y | VectorBits::Z);
  }

  v_f32_3::VectorBoolType isNaN(const v_f32_3 &v) noexcept {
    return _mm_castps_si128(isNaN(v.components));
  }

  v_f32_3::VectorBoolType isNaN(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return _mm_castps_si128(isNaN(a.components, b.components));
  }

  v_f32_3 addSubtract(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return vectorization::addSubtract(a.components, b.components);
  }

  v_f32_3 sqr(const v_f32_3 &v) noexcept {
    return sqr(v.components);
  }

  v_f32_3 sqrt(const v_f32_3 &v) noexcept {
    return sqrt(v.components);
  }

  v_f32_3 reciprocal(const v_f32_3 &v) noexcept {
    return reciprocal(v.components);
  }

  v_f32_3 rsqrt(const v_f32_3 &v) noexcept {
    return rsqrt(v.components);
  }

  v_f32_3 ceil(const v_f32_3 &v) noexcept {
    return ceil(v.components);
  }

  v_f32_3 floor(const v_f32_3 &v) noexcept {
    return floor(v.components);
  }

  v_f32_3 round(const v_f32_3 &v) noexcept {
    return round(v.components);
  }

  v_f32_3 fract(const v_f32_3 &v) noexcept {
    return fract(v.components);
  }

  v_f32_3 modulo(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return modulo(a.components, b.components);
  }

  v_f32_3 abs(const v_f32_3 &v) noexcept {
    return abs(v.components);
  }

  v_f32_3 clamp(const v_f32_3 &v, const v_f32_3 &lower, const v_f32_3 &upper) noexcept {
    return clamp(v.components, lower.components, upper.components);
  }

  v_f32_3 cross(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return cross3(v_f32_4(a.components), v_f32_4(b.components)).components;
  }

  ASizeT argmin(const v_f32_3 &v) noexcept {
    return argmin3(v_f32_4(v.components));
  }

  ASizeT argmax(const v_f32_3 &v) noexcept {
    return argmax3(v_f32_4(v.components));
  }

  bool anyTrue(const v_f32_3 &v) noexcept {
    return anyTrue3(v_f32_4(v.components));
  }

  bool anyFalse(const v_f32_3 &v) noexcept {
    return anyFalse3(v_f32_4(v.components));
  }

  bool allTrue(const v_f32_3 &v) noexcept {
    return allTrue3(v_f32_4(v.components));
  }

  bool allFalse(const v_f32_3 &v) noexcept {
    return allFalse3(v_f32_4(v.components));
  }
}
