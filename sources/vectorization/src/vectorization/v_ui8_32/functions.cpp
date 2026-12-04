#include "vectorization/v_ui8_32/functions.h"

#include "vectorization/v_ui8_32/accessors.h"
#include "vectorization/v_ui8_32/blends.h"
#include "vectorization/v_ui8_32/constants.h"
#include "vectorization/v_ui8_32/operators.h"

#include "vectorization/v_ui8_16/functions.h"
#include "vectorization/v_ui8_16/operators.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/highest_lane.h"

namespace vectorization {
  namespace {
    // One bit per lane, set where the lane is a set comparison mask
    [[nodiscard]] Int_32 laneBits(const v_ui8_32 &mask) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
      return _mm256_movemask_epi8(mask.components);
#else
      return _mm_movemask_epi8(lowerHalf(mask).components)
             | _mm_movemask_epi8(upperHalf(mask).components) << v_ui8_32::HALF_SIZE;
#endif
    }

    // The even-indexed components of even and the odd-indexed ones of odd
    v_ui8_32 alternate(const v_ui8_32 &even, const v_ui8_32 &odd) noexcept {
      return blend<
          false, true, false, true, false, true, false, true, false, true, false, true, false, true, false, true, false,
          true, false, true, false, true, false, true, false, true, false, true, false, true, false, true>(even, odd);
    }
  }

  v_ui8_32 andnot(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseAndNot(a.components, b.components);
#else
    return v_ui8_32(andnot(lowerHalf(a), lowerHalf(b)), andnot(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui8_32 sqr(const v_ui8_32 &v) noexcept {
    return v * v;
  }

  v_ui8_32 min(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_min_epu8(a.components, b.components);
#else
    return v_ui8_32(min(lowerHalf(a), lowerHalf(b)), min(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui8_32 minv(const v_ui8_32 &v) noexcept {
    return v_ui8_32(minv(min(lowerHalf(v), upperHalf(v))));
  }

  v_ui8_32::ValueType min(const v_ui8_32 &v) noexcept {
    return min(min(lowerHalf(v), upperHalf(v)));
  }

  v_ui8_32 max(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_max_epu8(a.components, b.components);
#else
    return v_ui8_32(max(lowerHalf(a), lowerHalf(b)), max(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui8_32 maxv(const v_ui8_32 &v) noexcept {
    return v_ui8_32(maxv(max(lowerHalf(v), upperHalf(v))));
  }

  v_ui8_32::ValueType max(const v_ui8_32 &v) noexcept {
    return max(max(lowerHalf(v), upperHalf(v)));
  }

  v_ui8_32 horizontalSumv(const v_ui8_32 &v) noexcept {
    return v_ui8_32(horizontalSumv(lowerHalf(v) + upperHalf(v)));
  }

  v_ui8_32::ValueType horizontalSum(const v_ui8_32 &v) noexcept {
    return horizontalSum(lowerHalf(v) + upperHalf(v));
  }

  v_ui8_32 dotv(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_ui8_32::ValueType dot(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_ui8_32 lengthv(const v_ui8_32 &v) noexcept {
    return horizontalSumv(v);
  }

  v_ui8_32::ValueType length(const v_ui8_32 &v) noexcept {
    return horizontalSum(v);
  }

  // The larger minus the smaller component, so that the difference doesn't wrap around
  v_ui8_32 distancev(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return horizontalSumv(max(a, b) - min(a, b));
  }

  v_ui8_32::ValueType distance(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return horizontalSum(max(a, b) - min(a, b));
  }

  v_ui8_32 multiplyAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    return a * b + c;
  }

  v_ui8_32 multiplySub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    return a * b - c;
  }

  v_ui8_32 multiplyAddSub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    return addSubtract(a * b, c);
  }

  v_ui8_32 multiplySubAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    const v_ui8_32 product = a * b;
    return alternate(product + c, product - c);
  }

  v_ui8_32 negativeMultiplyAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    return c - a * b;
  }

  v_ui8_32 negativeMultiplySub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept {
    return Zero<v_ui8_32>() - a * b - c;
  }

  v_ui8_32 addSubtract(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return alternate(a - b, a + b);
  }

  v_ui8_32 modulo(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return a % b;
  }

  v_ui8_32 clamp(const v_ui8_32 &v, const v_ui8_32 &lower, const v_ui8_32 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_ui8_32 &v) noexcept {
    return highestLane(laneBits(v == minv(v)));
  }

  ASizeT argmax(const v_ui8_32 &v) noexcept {
    return highestLane(laneBits(v == maxv(v)));
  }

  bool anyTrue(const v_ui8_32 &v) noexcept {
    return !allFalse(v);
  }

  bool anyFalse(const v_ui8_32 &v) noexcept {
    return !allTrue(v);
  }

  bool allTrue(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_testc_si256(v.components, MaskAll<v_ui8_32::PackedType>()) != 0;
#else
    return allTrue(lowerHalf(v) & upperHalf(v));
#endif
  }

  bool allFalse(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_testz_si256(v.components, v.components) != 0;
#else
    return allFalse(lowerHalf(v) | upperHalf(v));
#endif
  }
}
