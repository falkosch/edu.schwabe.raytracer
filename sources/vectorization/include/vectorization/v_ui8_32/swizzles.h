#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/swizzles/swizzle_256i.h"
#else
#include "accessors.h"
#include "vectorization/v_ui8_16/swizzles.h"
#endif

namespace vectorization {
  // Swizzles both 128-bit halves by the same indices (0 to 15, within the half)
  template <ASizeT... Indices>
  v_ui8_32 swizzle(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return swizzle8<Indices...>(v.components);
#else
    return v_ui8_32(swizzle<Indices...>(lowerHalf(v)), swizzle<Indices...>(upperHalf(v)));
#endif
  }

  // The component Index in all lanes of both halves
  template <ASizeT Index>
  v_ui8_32 broadcastComponent(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return broadcast8<Index>(v.components);
#else
    if constexpr (Index < v_ui8_32::HALF_SIZE) {
      return v_ui8_32(broadcastComponent<Index>(lowerHalf(v)));
    } else {
      return v_ui8_32(broadcastComponent<Index - v_ui8_32::HALF_SIZE>(upperHalf(v)));
    }
#endif
  }
}
