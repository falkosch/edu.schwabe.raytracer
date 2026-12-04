#include "vectorization/v_ui64_8/functions.h"

#include "vectorization/v_ui64_8/accessors.h"
#include "vectorization/v_ui64_8/operators.h"

#include "vectorization/v_ui64_4/functions.h"
#include "vectorization/v_ui64_4/operators.h"

#include "vectorization/functions/highest_lane.h"

#include "vectorization/v_i64_8/functions.h"
#include "vectorization/v_i64_8/type.h"

#include <bit>

namespace vectorization {
  namespace {
    // One bit per lane (VectorBits::X1 ... X8), set where the lane is a set comparison mask: the signs of the lanes as
    // v_i64_8's
    [[nodiscard]] Int_32 laneBits(const v_ui64_8 &mask) noexcept {
      return static_cast<Int_32>(isNegative(std::bit_cast<v_i64_8>(mask)));
    }
  }

  v_ui64_8 andnot(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(andnot(lowerHalf(a), lowerHalf(b)), andnot(upperHalf(a), upperHalf(b)));
  }

  v_ui64_8 sqr(const v_ui64_8 &v) noexcept {
    return v_ui64_8(sqr(lowerHalf(v)), sqr(upperHalf(v)));
  }

  v_ui64_8 min(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(min(lowerHalf(a), lowerHalf(b)), min(upperHalf(a), upperHalf(b)));
  }

  v_ui64_8 minv(const v_ui64_8 &v) noexcept {
    return v_ui64_8(minv(min(lowerHalf(v), upperHalf(v))));
  }

  v_ui64_8::ValueType min(const v_ui64_8 &v) noexcept {
    return min(min(lowerHalf(v), upperHalf(v)));
  }

  v_ui64_8 max(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(max(lowerHalf(a), lowerHalf(b)), max(upperHalf(a), upperHalf(b)));
  }

  v_ui64_8 maxv(const v_ui64_8 &v) noexcept {
    return v_ui64_8(maxv(max(lowerHalf(v), upperHalf(v))));
  }

  v_ui64_8::ValueType max(const v_ui64_8 &v) noexcept {
    return max(max(lowerHalf(v), upperHalf(v)));
  }

  v_ui64_8 horizontalSumv(const v_ui64_8 &v) noexcept {
    return v_ui64_8(horizontalSumv(lowerHalf(v) + upperHalf(v)));
  }

  v_ui64_8::ValueType horizontalSum(const v_ui64_8 &v) noexcept {
    return horizontalSum(lowerHalf(v) + upperHalf(v));
  }

  v_ui64_8 dotv(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_ui64_8::ValueType dot(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return horizontalSum(a * b);
  }

  v_ui64_8 lengthv(const v_ui64_8 &v) noexcept {
    return horizontalSumv(v);
  }

  v_ui64_8::ValueType length(const v_ui64_8 &v) noexcept {
    return horizontalSum(v);
  }

  v_ui64_8 distancev(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return lengthv(max(a, b) - min(a, b));
  }

  v_ui64_8::ValueType distance(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return length(max(a, b) - min(a, b));
  }

  v_ui64_8 multiplyAdd(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        multiplyAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)), multiplyAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 multiplySub(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        multiplySub(lowerHalf(a), lowerHalf(b), lowerHalf(c)), multiplySub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 multiplyAddSub(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        multiplyAddSub(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        multiplyAddSub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 multiplySubAdd(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        multiplySubAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        multiplySubAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 negativeMultiplyAdd(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        negativeMultiplyAdd(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        negativeMultiplyAdd(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 negativeMultiplySub(const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) noexcept {
    return v_ui64_8(
        negativeMultiplySub(lowerHalf(a), lowerHalf(b), lowerHalf(c)),
        negativeMultiplySub(upperHalf(a), upperHalf(b), upperHalf(c))
    );
  }

  v_ui64_8 addSubtract(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(addSubtract(lowerHalf(a), lowerHalf(b)), addSubtract(upperHalf(a), upperHalf(b)));
  }

  v_ui64_8 modulo(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(modulo(lowerHalf(a), lowerHalf(b)), modulo(upperHalf(a), upperHalf(b)));
  }

  v_ui64_8 clamp(const v_ui64_8 &v, const v_ui64_8 &lower, const v_ui64_8 &upper) noexcept {
    return max(lower, min(v, upper));
  }

  ASizeT argmin(const v_ui64_8 &v) noexcept {
    return highestLane(laneBits(v == minv(v)));
  }

  ASizeT argmax(const v_ui64_8 &v) noexcept {
    return highestLane(laneBits(v == maxv(v)));
  }

  bool anyTrue(const v_ui64_8 &v) noexcept {
    return anyTrue(lowerHalf(v)) || anyTrue(upperHalf(v));
  }

  bool anyFalse(const v_ui64_8 &v) noexcept {
    return anyFalse(lowerHalf(v)) || anyFalse(upperHalf(v));
  }

  bool allTrue(const v_ui64_8 &v) noexcept {
    return allTrue(lowerHalf(v)) && allTrue(upperHalf(v));
  }

  bool allFalse(const v_ui64_8 &v) noexcept {
    return allFalse(lowerHalf(v)) && allFalse(upperHalf(v));
  }
}
