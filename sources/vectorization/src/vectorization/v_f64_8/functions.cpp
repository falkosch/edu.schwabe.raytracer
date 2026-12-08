#include "vectorization/v_f64_8/functions.h"

#include "vectorization/v_f64_8/accessors.h"
#include "vectorization/v_f64_8/constants.h"
#include "vectorization/v_f64_8/operators.h"

#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/swizzles.h"
#include "vectorization/v_i64_8/accessors.h"
#include "vectorization/v_i64_8/functions.h"

#include "vectorization/functions/highest_lane.h"

#include <cassert>

namespace vectorization {
  v_f64_8::BoolType isNegative(const v_f64_8 &v) noexcept {
    return isNegative(lowerHalf(v)) | isNegative(upperHalf(v)) << v_f64_8::HALF_SIZE;
  }

  v_f64_8::VectorBoolType isNaN(const v_f64_8 &v) noexcept {
    return v_i64_8(isNaN(lowerHalf(v)), isNaN(upperHalf(v)));
  }

  v_f64_8::VectorBoolType isNaN(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(isNaN(lowerHalf(a), lowerHalf(b)), isNaN(upperHalf(a), upperHalf(b)));
  }

  v_f64_8 abs(const v_f64_8 &v) noexcept {
    return v_f64_8(abs(lowerHalf(v)), abs(upperHalf(v)));
  }

  v_f64_8 sqr(const v_f64_8 &v) noexcept {
    return v_f64_8(sqr(lowerHalf(v)), sqr(upperHalf(v)));
  }

  v_f64_8 sqrt(const v_f64_8 &v) noexcept {
    return v_f64_8(sqrt(lowerHalf(v)), sqrt(upperHalf(v)));
  }

  v_f64_8 reciprocal(const v_f64_8 &v) noexcept {
    return v_f64_8(reciprocal(lowerHalf(v)), reciprocal(upperHalf(v)));
  }

  v_f64_8 rsqrt(const v_f64_8 &v) noexcept {
    return v_f64_8(rsqrt(lowerHalf(v)), rsqrt(upperHalf(v)));
  }

  v_f64_8 ceil(const v_f64_8 &v) noexcept {
    return v_f64_8(ceil(lowerHalf(v)), ceil(upperHalf(v)));
  }

  v_f64_8 floor(const v_f64_8 &v) noexcept {
    return v_f64_8(floor(lowerHalf(v)), floor(upperHalf(v)));
  }

  v_f64_8 round(const v_f64_8 &v) noexcept {
    return v_f64_8(round(lowerHalf(v)), round(upperHalf(v)));
  }

  v_f64_8 fract(const v_f64_8 &v) noexcept {
    return v_f64_8(fract(lowerHalf(v)), fract(upperHalf(v)));
  }

  v_f64_8 min(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(min(lowerHalf(a), lowerHalf(b)), min(upperHalf(a), upperHalf(b)));
  }

  v_f64_8 minv(const v_f64_8 &v) noexcept {
    return v_f64_8(minv(min(lowerHalf(v), upperHalf(v))));
  }

  v_f64_8::ValueType min(const v_f64_8 &v) noexcept {
    return min(min(lowerHalf(v), upperHalf(v)));
  }

  v_f64_8 max(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(max(lowerHalf(a), lowerHalf(b)), max(upperHalf(a), upperHalf(b)));
  }

  v_f64_8 maxv(const v_f64_8 &v) noexcept {
    return v_f64_8(maxv(max(lowerHalf(v), upperHalf(v))));
  }

  v_f64_8::ValueType max(const v_f64_8 &v) noexcept {
    return max(max(lowerHalf(v), upperHalf(v)));
  }

  v_f64_8 horizontalSumv(const v_f64_8 &v) noexcept {
    return v_f64_8(horizontalSumv(lowerHalf(v) + upperHalf(v)));
  }

  v_f64_8::ValueType horizontalSum(const v_f64_8 &v) noexcept {
    return horizontalSum(lowerHalf(v) + upperHalf(v));
  }

  v_f64_8 dotv(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_f64_8::ValueType dot(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_f64_8 lengthv(const v_f64_8 &v) noexcept {
    return sqrt(dotv(v, v));
  }

  v_f64_8::ValueType length(const v_f64_8 &v) noexcept {
    return x1(lengthv(v));
  }

  v_f64_8 rlengthv(const v_f64_8 &v) noexcept {
    return rsqrt(dotv(v, v));
  }

  v_f64_8::ValueType rlength(const v_f64_8 &v) noexcept {
    return x1(rlengthv(v));
  }

  v_f64_8 normalize(const v_f64_8 &v) noexcept {
    assert(dot(v, v) > Zero<v_f64_8::ValueType>() && "normalize of zero-length vector");
#ifdef VECTORIZATION_APPROXIMATIONS
    return v * rlengthv(v);
#else
    return v / lengthv(v);
#endif
  }

  v_f64_8 distancev(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return lengthv(b - a);
  }

  v_f64_8::ValueType distance(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return length(b - a);
  }

  v_f64_8 reflect(const v_f64_8 &incident, const v_f64_8 &normal) noexcept {
    return reflect(incident, normal, dotv(normal, incident));
  }

  v_f64_8 reflect(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI) noexcept {
    return negativeMultiplyAdd(normal, NdotI + NdotI, incident);
  }

  v_f64_8 refractEta(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &eta) noexcept {
    return refractEta(incident, normal, dotv(normal, incident), eta);
  }

  v_f64_8
  refractEta(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI, const v_f64_8 &eta) noexcept {
    // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
    const auto etaNdotI = eta * NdotI;
    const auto sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
    const auto cosSqrPhiT = One<v_f64_8>() - sinSqrPhiT;

    if (isNegative(cosSqrPhiT)) {
      // Total internal reflection
      return Zero<v_f64_8>();
    }

    return multiplySub(eta, incident, (etaNdotI + sqrt(cosSqrPhiT)) * normal);
  }

  v_f64_8 refract(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &eta) noexcept {
    return refract(incident, normal, dotv(normal, incident), eta);
  }

  v_f64_8 refract(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI, const v_f64_8 &eta) noexcept {
    if (isNegative(NdotI)) {
      return refractEta(incident, normal, NdotI, v_f64_8(xxxx(lowerHalf(eta))));
    }
    return refractEta(incident, -normal, -NdotI, v_f64_8(yyyy(lowerHalf(eta))));
  }

  v_f64_8 refract(
      const v_f64_8::VectorBoolType &cullingOrientation, const v_f64_8 &incident, const v_f64_8 &normal,
      const v_f64_8 &eta
  ) noexcept {
    return refract(cullingOrientation, incident, normal, dotv(normal, incident), eta);
  }

  v_f64_8 refract(
      const v_f64_8::VectorBoolType &cullingOrientation, const v_f64_8 &incident, const v_f64_8 &normal,
      const v_f64_8 &NdotI, const v_f64_8 &eta
  ) noexcept {
    if (x1(cullingOrientation)) // => NdotI < 0
    {
      return refractEta(incident, normal, NdotI, v_f64_8(xxxx(lowerHalf(eta))));
    }
    if (x2(cullingOrientation)) // => NdotI > 0
    {
      return refractEta(incident, -normal, -NdotI, v_f64_8(yyyy(lowerHalf(eta))));
    }
    // cullingOrientation is zero => "no culling" set => no implicit ray-orientation set
    return refract(incident, normal, NdotI, eta);
  }

  v_f64_8 mix(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &factor) noexcept {
    return v_f64_8(
        mix(lowerHalf(a), lowerHalf(b), lowerHalf(factor)), mix(upperHalf(a), upperHalf(b), upperHalf(factor))
    );
  }

  v_f64_8 mix(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8::ValueType factor) noexcept {
    return mix(a, b, v_f64_8(factor));
  }

  v_f64_8 multiplyAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        multiplyAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)), multiplyAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 multiplySub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        multiplySub(lowerHalf(a), lowerHalf(b), lowerHalf(c)), multiplySub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 multiplyAddSub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        multiplyAddSub(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        multiplyAddSub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 multiplySubAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        multiplySubAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        multiplySubAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 negativeMultiplyAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        negativeMultiplyAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        negativeMultiplyAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 negativeMultiplySub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept {
    return v_f64_8(
        negativeMultiplySub(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        negativeMultiplySub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_f64_8 addSubtract(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(addSubtract(lowerHalf(a), lowerHalf(b)), addSubtract(upperHalf(a), upperHalf(b)));
  }

  v_f64_8 modulo(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(modulo(lowerHalf(a), lowerHalf(b)), modulo(upperHalf(a), upperHalf(b)));
  }

  v_f64_8 clamp(const v_f64_8 &v, const v_f64_8 &lower, const v_f64_8 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_f64_8 &v) noexcept {
    return highestLane(static_cast<Int_32>(isNegative(v == minv(v))));
  }

  ASizeT argmax(const v_f64_8 &v) noexcept {
    return highestLane(static_cast<Int_32>(isNegative(v == maxv(v))));
  }

  bool anyTrue(const v_f64_8 &v) noexcept {
    return anyTrue(lowerHalf(v)) || anyTrue(upperHalf(v));
  }

  bool anyFalse(const v_f64_8 &v) noexcept {
    return anyFalse(lowerHalf(v)) || anyFalse(upperHalf(v));
  }

  bool allTrue(const v_f64_8 &v) noexcept {
    return allTrue(lowerHalf(v)) && allTrue(upperHalf(v));
  }

  bool allFalse(const v_f64_8 &v) noexcept {
    return allFalse(lowerHalf(v)) && allFalse(upperHalf(v));
  }

  v_f64_8 gather(const v_f64_8::ValueType *values, const v_i64_8 &indices) noexcept {
    return v_f64_8(gather(values, lowerHalf(indices)), gather(values, upperHalf(indices)));
  }
}
