#include "vectorization/v_ui16_16/functions.h"

#include "vectorization/v_ui16_16/accessors.h"
#include "vectorization/v_ui16_16/blends.h"
#include "vectorization/v_ui16_16/constants.h"
#include "vectorization/v_ui16_16/operators.h"

#include "vectorization/v_ui16_8/functions.h"
#include "vectorization/v_ui16_8/operators.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/highest_lane.h"

namespace vectorization {
  namespace {
    // One bit per lane, set where the lane is a set comparison mask
    [[nodiscard]] Int_32 laneBits(const v_ui16_16 &mask) noexcept {
      return _mm_movemask_epi8(_mm_packs_epi16(lowerHalf(mask).components, upperHalf(mask).components));
    }

    // The even-indexed components of even and the odd-indexed ones of odd
    v_ui16_16 alternate(const v_ui16_16 &even, const v_ui16_16 &odd) noexcept {
      return blend<
          false, true, false, true, false, true, false, true, false, true, false, true, false, true, false, true>(
          even, odd
      );
    }
  }

  v_ui16_16 andnot(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseAndNot(a.components, b.components);
#else
    return v_ui16_16(andnot(lowerHalf(a), lowerHalf(b)), andnot(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui16_16 sqr(const v_ui16_16 &v) noexcept {
    return v * v;
  }

  v_ui16_16 min(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_min_epu16(a.components, b.components);
#else
    return v_ui16_16(min(lowerHalf(a), lowerHalf(b)), min(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui16_16 minv(const v_ui16_16 &v) noexcept {
    return v_ui16_16(minv(min(lowerHalf(v), upperHalf(v))));
  }

  v_ui16_16::ValueType min(const v_ui16_16 &v) noexcept {
    return min(min(lowerHalf(v), upperHalf(v)));
  }

  v_ui16_16 max(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_max_epu16(a.components, b.components);
#else
    return v_ui16_16(max(lowerHalf(a), lowerHalf(b)), max(upperHalf(a), upperHalf(b)));
#endif
  }

  v_ui16_16 maxv(const v_ui16_16 &v) noexcept {
    return v_ui16_16(maxv(max(lowerHalf(v), upperHalf(v))));
  }

  v_ui16_16::ValueType max(const v_ui16_16 &v) noexcept {
    return max(max(lowerHalf(v), upperHalf(v)));
  }

  v_ui16_16 horizontalSumv(const v_ui16_16 &v) noexcept {
    return v_ui16_16(horizontalSumv(lowerHalf(v) + upperHalf(v)));
  }

  v_ui16_16::ValueType horizontalSum(const v_ui16_16 &v) noexcept {
    return horizontalSum(lowerHalf(v) + upperHalf(v));
  }

  v_ui16_16 dotv(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_ui16_16::ValueType dot(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_ui16_16 lengthv(const v_ui16_16 &v) noexcept {
    return horizontalSumv(v);
  }

  v_ui16_16::ValueType length(const v_ui16_16 &v) noexcept {
    return horizontalSum(v);
  }

  // The larger minus the smaller component, so that the difference doesn't wrap around
  v_ui16_16 distancev(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return horizontalSumv(max(a, b) - min(a, b));
  }

  v_ui16_16::ValueType distance(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return horizontalSum(max(a, b) - min(a, b));
  }

  v_ui16_16 multiplyAdd(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    return a * b + c;
  }

  v_ui16_16 multiplySub(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    return a * b - c;
  }

  v_ui16_16 multiplyAddSub(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    return addSubtract(a * b, c);
  }

  v_ui16_16 multiplySubAdd(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    const v_ui16_16 product = a * b;
    return alternate(product + c, product - c);
  }

  v_ui16_16 negativeMultiplyAdd(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    return c - a * b;
  }

  v_ui16_16 negativeMultiplySub(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &c) noexcept {
    return Zero<v_ui16_16>() - a * b - c;
  }

  v_ui16_16 addSubtract(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return alternate(a - b, a + b);
  }

  v_ui16_16 modulo(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
    return a % b;
  }

  v_ui16_16 clamp(const v_ui16_16 &v, const v_ui16_16 &lower, const v_ui16_16 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_ui16_16 &v) noexcept {
    return highestLane(laneBits(v == minv(v)));
  }

  ASizeT argmax(const v_ui16_16 &v) noexcept {
    return highestLane(laneBits(v == maxv(v)));
  }

  bool anyTrue(const v_ui16_16 &v) noexcept {
    return !allFalse(v);
  }

  bool anyFalse(const v_ui16_16 &v) noexcept {
    return !allTrue(v);
  }

  bool allTrue(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_testc_si256(v.components, MaskAll<v_ui16_16::PackedType>()) != 0;
#else
    return allTrue(lowerHalf(v) & upperHalf(v));
#endif
  }

  bool allFalse(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_testz_si256(v.components, v.components) != 0;
#else
    return allFalse(lowerHalf(v) | upperHalf(v));
#endif
  }
}
