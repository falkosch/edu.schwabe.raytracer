#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <bool SelectX, bool SelectY>
  // generic blend of two vectors
  [[nodiscard]] PackedFloat2_128 blend(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  template <>
  // pass through a
  [[nodiscard]] PackedFloat2_128 blend<false, false>(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  template <>
  // pass through b
  [[nodiscard]] PackedFloat2_128 blend<true, true>(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  template <>
  // x(a), y(b)
  [[nodiscard]] PackedFloat2_128 blend<false, true>(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  template <>
  // x(b), y(a)
  [[nodiscard]] PackedFloat2_128 blend<true, false>(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;
}
