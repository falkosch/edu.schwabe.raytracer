#pragma once

#include "type.h"

#include "vectorization/swizzles/swizzle_128i.h"

namespace vectorization {
  // Lane i of the result is the lane of v that index i names
  template <ASizeT... Indices>
  v_ui16_8 swizzle(const v_ui16_8 &v) noexcept {
    return swizzle16<Indices...>(v.components);
  }

  // The component Index in all lanes
  template <ASizeT Index>
  v_ui16_8 broadcastComponent(const v_ui16_8 &v) noexcept {
    return broadcast16<Index>(v.components);
  }
}
