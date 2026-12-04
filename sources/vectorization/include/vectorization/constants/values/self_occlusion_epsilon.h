#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T SelfOcclusionEpsilon() noexcept;

  template <>
  [[nodiscard]] Float_32 SelfOcclusionEpsilon<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 SelfOcclusionEpsilon<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 SelfOcclusionEpsilon<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 SelfOcclusionEpsilon<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 SelfOcclusionEpsilon<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 SelfOcclusionEpsilon<PackedFloat4_256>() noexcept;
}
