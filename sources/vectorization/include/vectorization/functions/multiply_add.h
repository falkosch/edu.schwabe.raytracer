#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // a * b + c (fused when FMA available)
  [[nodiscard]] Float_32 multiplyAdd(Float_32 a, Float_32 b, Float_32 c) noexcept;
  [[nodiscard]] Float_64 multiplyAdd(Float_64 a, Float_64 b, Float_64 c) noexcept;

  [[nodiscard]] PackedFloat4_128
  multiplyAdd(const PackedFloat4_128 &a, const PackedFloat4_128 &b, const PackedFloat4_128 &c) noexcept;
  [[nodiscard]] PackedFloat2_128
  multiplyAdd(const PackedFloat2_128 &a, const PackedFloat2_128 &b, const PackedFloat2_128 &c) noexcept;

  [[nodiscard]] PackedFloat8_256
  multiplyAdd(const PackedFloat8_256 &a, const PackedFloat8_256 &b, const PackedFloat8_256 &c) noexcept;
  [[nodiscard]] PackedFloat4_256
  multiplyAdd(const PackedFloat4_256 &a, const PackedFloat4_256 &b, const PackedFloat4_256 &c) noexcept;

  [[nodiscard]] PackedFloat4_128
  multiplyAddX(const PackedFloat4_128 &a, const PackedFloat4_128 &b, const PackedFloat4_128 &c) noexcept;
  [[nodiscard]] PackedFloat2_128
  multiplyAddX(const PackedFloat2_128 &a, const PackedFloat2_128 &b, const PackedFloat2_128 &c) noexcept;
}
