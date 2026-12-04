#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/swizzles/swizzle_256i.h"
#else
#include "accessors.h"
#include "vectorization/v_ui16_8/swizzles.h"
#endif

namespace vectorization {
  // Swizzles both 128-bit halves by the same indices (0 to 7, within the half)
  template <ASizeT... Indices>
  v_ui16_16 swizzle(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return swizzle16<Indices...>(v.components);
#else
    return v_ui16_16(swizzle<Indices...>(lowerHalf(v)), swizzle<Indices...>(upperHalf(v)));
#endif
  }

  // The component Index in all lanes of both halves
  template <ASizeT Index>
  v_ui16_16 broadcastComponent(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return broadcast16<Index>(v.components);
#else
    if constexpr (Index < v_ui16_16::HALF_SIZE) {
      return v_ui16_16(broadcastComponent<Index>(lowerHalf(v)));
    } else {
      return v_ui16_16(broadcastComponent<Index - v_ui16_16::HALF_SIZE>(upperHalf(v)));
    }
#endif
  }
}
