#pragma once

#include "type.h"

#include "vectorization/swizzles/swizzle_128i.h"

namespace vectorization {
  // Lane i of the result is the lane of v that index i names
  template <ASizeT... Indices>
  v_ui8_16 swizzle(const v_ui8_16 &v) noexcept {
    return swizzle8<Indices...>(v.components);
  }

  // The component Index in all lanes
  template <ASizeT Index>
  v_ui8_16 broadcastComponent(const v_ui8_16 &v) noexcept {
    return broadcast8<Index>(v.components);
  }
}
