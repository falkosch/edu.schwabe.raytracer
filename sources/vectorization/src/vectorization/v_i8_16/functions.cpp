#include "vectorization/v_i8_16/functions.h"

#include "vectorization/v_i8_16/accessors.h"
#include "vectorization/v_i8_16/blends.h"
#include "vectorization/v_i8_16/constants.h"
#include "vectorization/v_i8_16/operators.h"
#include "vectorization/v_i8_16/swizzles.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/highest_lane.h"

#include <limits>

namespace vectorization {
  namespace {
    // The component that is the lowest unsigned number once the given bits are flipped, in x1; the other lanes are
    // unspecified. Flipping the sign bit gives the minimum, flipping the others the maximum.
    v_i8_16 lowestToX1(const v_i8_16 &v, const v_i8_16::PackedType &flippedBits) noexcept {
      const auto ascending = _mm_xor_si128(v.components, flippedBits);
      // the lower one of both bytes of each 16-bit lane in its lower byte, 0 in the upper one
      const auto lowerOfPairs = _mm_min_epu8(ascending, _mm_srli_epi16(ascending, 8));
      return _mm_xor_si128(_mm_minpos_epu16(lowerOfPairs), flippedBits);
    }

    v_i8_16 minimumToX1(const v_i8_16 &v) noexcept {
      return lowestToX1(v, _mm_set1_epi8(std::numeric_limits<v_i8_16::ValueType>::min()));
    }

    v_i8_16 maximumToX1(const v_i8_16 &v) noexcept {
      return lowestToX1(v, _mm_set1_epi8(std::numeric_limits<v_i8_16::ValueType>::max()));
    }

    // The sum of the components in x1, the other lanes are unspecified. The unsigned sum has the same lower 8 bits.
    v_i8_16 sumToX1(const v_i8_16 &v) noexcept {
      const auto sumsOf8 = _mm_sad_epu8(v.components, Zero<v_i8_16::PackedType>());
      return _mm_add_epi8(sumsOf8, _mm_unpackhi_epi64(sumsOf8, sumsOf8));
    }

    // The even-indexed components of even and the odd-indexed ones of odd
    v_i8_16 alternate(const v_i8_16 &even, const v_i8_16 &odd) noexcept {
      return blend<
          false, true, false, true, false, true, false, true, false, true, false, true, false, true, false, true>(
          even, odd
      );
    }
  }

  v_i8_16 andnot(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return bitwiseAndNot(a.components, b.components);
  }

  Int_32 isNegative(const v_i8_16 &v) noexcept {
    return _mm_movemask_epi8(v.components);
  }

  v_i8_16 abs(const v_i8_16 &v) noexcept {
    return _mm_abs_epi8(v.components);
  }

  v_i8_16 sqr(const v_i8_16 &v) noexcept {
    return v * v;
  }

  v_i8_16 min(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return _mm_min_epi8(a.components, b.components);
  }

  v_i8_16 minv(const v_i8_16 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(minimumToX1(v));
  }

  v_i8_16::ValueType min(const v_i8_16 &v) noexcept {
    return x1(minimumToX1(v));
  }

  v_i8_16 max(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return _mm_max_epi8(a.components, b.components);
  }

  v_i8_16 maxv(const v_i8_16 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(maximumToX1(v));
  }

  v_i8_16::ValueType max(const v_i8_16 &v) noexcept {
    return x1(maximumToX1(v));
  }

  v_i8_16 horizontalSumv(const v_i8_16 &v) noexcept {
    return broadcastComponent<VectorIndices::X1>(sumToX1(v));
  }

  v_i8_16::ValueType horizontalSum(const v_i8_16 &v) noexcept {
    return x1(sumToX1(v));
  }

  v_i8_16 dotv(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_i8_16::ValueType dot(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_i8_16 lengthv(const v_i8_16 &v) noexcept {
    return horizontalSumv(abs(v));
  }

  v_i8_16::ValueType length(const v_i8_16 &v) noexcept {
    return horizontalSum(abs(v));
  }

  // The larger minus the smaller component: also where that overflows, its bits are those of the unsigned difference,
  // which abs(a - b) would negate
  v_i8_16 distancev(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return horizontalSumv(max(a, b) - min(a, b));
  }

  v_i8_16::ValueType distance(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return horizontalSum(max(a, b) - min(a, b));
  }

  v_i8_16 multiplyAdd(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    return a * b + c;
  }

  v_i8_16 multiplySub(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    return a * b - c;
  }

  v_i8_16 multiplyAddSub(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    return addSubtract(a * b, c);
  }

  v_i8_16 multiplySubAdd(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    const v_i8_16 product = a * b;
    return alternate(product + c, product - c);
  }

  v_i8_16 negativeMultiplyAdd(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    return c - a * b;
  }

  v_i8_16 negativeMultiplySub(const v_i8_16 &a, const v_i8_16 &b, const v_i8_16 &c) noexcept {
    return -(a * b) - c;
  }

  v_i8_16 addSubtract(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return alternate(a - b, a + b);
  }

  v_i8_16 modulo(const v_i8_16 &a, const v_i8_16 &b) noexcept {
    return a % b;
  }

  v_i8_16 clamp(const v_i8_16 &v, const v_i8_16 &lower, const v_i8_16 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_i8_16 &v) noexcept {
    return highestLane(isNegative(v == minv(v)));
  }

  ASizeT argmax(const v_i8_16 &v) noexcept {
    return highestLane(isNegative(v == maxv(v)));
  }

  bool anyTrue(const v_i8_16 &v) noexcept {
    return !allFalse(v);
  }

  bool anyFalse(const v_i8_16 &v) noexcept {
    return !allTrue(v);
  }

  bool allTrue(const v_i8_16 &v) noexcept {
    return _mm_testc_si128(v.components, MaskAll<v_i8_16::PackedType>()) != 0;
  }

  bool allFalse(const v_i8_16 &v) noexcept {
    return _mm_testz_si128(v.components, v.components) != 0;
  }
}
