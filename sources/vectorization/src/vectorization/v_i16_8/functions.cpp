#include "vectorization/v_i16_8/functions.h"

#include "vectorization/v_i16_8/accessors.h"
#include "vectorization/v_i16_8/blends.h"
#include "vectorization/v_i16_8/constants.h"
#include "vectorization/v_i16_8/operators.h"
#include "vectorization/v_i16_8/swizzles.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/highest_lane.h"

#include <limits>

namespace vectorization {
  namespace {
    // The component that is the lowest unsigned number once the given bits are flipped, in x1; the other lanes are
    // unspecified. Flipping the sign bit gives the minimum, flipping the others the maximum.
    v_i16_8 lowestToX1(const v_i16_8 &v, const v_i16_8::PackedType &flippedBits) noexcept {
      return _mm_xor_si128(_mm_minpos_epu16(_mm_xor_si128(v.components, flippedBits)), flippedBits);
    }

    v_i16_8 minimumToX1(const v_i16_8 &v) noexcept {
      return lowestToX1(v, _mm_set1_epi16(std::numeric_limits<v_i16_8::ValueType>::min()));
    }

    v_i16_8 maximumToX1(const v_i16_8 &v) noexcept {
      return lowestToX1(v, _mm_set1_epi16(std::numeric_limits<v_i16_8::ValueType>::max()));
    }

    // The sum of the components in x1, the other lanes are unspecified
    v_i16_8 sumToX1(const v_i16_8 &v) noexcept {
      const v_i16_8 sumsOf2 = v + v_i16_8(_mm_srli_si128(v.components, 8));
      const v_i16_8 sumsOf4 = sumsOf2 + v_i16_8(_mm_srli_si128(sumsOf2.components, 4));
      return sumsOf4 + v_i16_8(_mm_srli_si128(sumsOf4.components, 2));
    }

    // The even-indexed components of even and the odd-indexed ones of odd
    v_i16_8 alternate(const v_i16_8 &even, const v_i16_8 &odd) noexcept {
      return blend<false, true, false, true, false, true, false, true>(even, odd);
    }
  }

  v_i16_8 andnot(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return bitwiseAndNot(a.components, b.components);
  }

  Int_32 isNegative(const v_i16_8 &v) noexcept {
    return _mm_movemask_epi8(_mm_packs_epi16(v.components, Zero<v_i16_8::PackedType>()));
  }

  v_i16_8 abs(const v_i16_8 &v) noexcept {
    return _mm_abs_epi16(v.components);
  }

  v_i16_8 sqr(const v_i16_8 &v) noexcept {
    return v * v;
  }

  v_i16_8 min(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_min_epi16(a.components, b.components);
  }

  v_i16_8 minv(const v_i16_8 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(minimumToX1(v));
  }

  v_i16_8::ValueType min(const v_i16_8 &v) noexcept {
    return x1(minimumToX1(v));
  }

  v_i16_8 max(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_max_epi16(a.components, b.components);
  }

  v_i16_8 maxv(const v_i16_8 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(maximumToX1(v));
  }

  v_i16_8::ValueType max(const v_i16_8 &v) noexcept {
    return x1(maximumToX1(v));
  }

  v_i16_8 horizontalSumv(const v_i16_8 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(sumToX1(v));
  }

  v_i16_8::ValueType horizontalSum(const v_i16_8 &v) noexcept {
    return x1(sumToX1(v));
  }

  v_i16_8 dotv(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_i16_8::ValueType dot(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_i16_8 lengthv(const v_i16_8 &v) noexcept {
    return horizontalSumv(abs(v));
  }

  v_i16_8::ValueType length(const v_i16_8 &v) noexcept {
    return horizontalSum(abs(v));
  }

  // The larger minus the smaller component: also where that overflows, its bits are those of the unsigned difference,
  // which abs(a - b) would negate
  v_i16_8 distancev(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return horizontalSumv(max(a, b) - min(a, b));
  }

  v_i16_8::ValueType distance(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return horizontalSum(max(a, b) - min(a, b));
  }

  v_i16_8 multiplyAdd(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    return a * b + c;
  }

  v_i16_8 multiplySub(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    return a * b - c;
  }

  v_i16_8 multiplyAddSub(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    return addSubtract(a * b, c);
  }

  v_i16_8 multiplySubAdd(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    const v_i16_8 product = a * b;
    return alternate(product + c, product - c);
  }

  v_i16_8 negativeMultiplyAdd(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    return c - a * b;
  }

  v_i16_8 negativeMultiplySub(const v_i16_8 &a, const v_i16_8 &b, const v_i16_8 &c) noexcept {
    return -(a * b) - c;
  }

  v_i16_8 addSubtract(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return alternate(a - b, a + b);
  }

  v_i16_8 modulo(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return a % b;
  }

  v_i16_8 clamp(const v_i16_8 &v, const v_i16_8 &lower, const v_i16_8 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_i16_8 &v) noexcept {
    return highestLane(isNegative(v == minv(v)));
  }

  ASizeT argmax(const v_i16_8 &v) noexcept {
    return highestLane(isNegative(v == maxv(v)));
  }

  bool anyTrue(const v_i16_8 &v) noexcept {
    return !allFalse(v);
  }

  bool anyFalse(const v_i16_8 &v) noexcept {
    return !allTrue(v);
  }

  bool allTrue(const v_i16_8 &v) noexcept {
    return _mm_testc_si128(v.components, MaskAll<v_i16_8::PackedType>()) != 0;
  }

  bool allFalse(const v_i16_8 &v) noexcept {
    return _mm_testz_si128(v.components, v.components) != 0;
  }
}
