#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Int_8 abs(Int_8 value) noexcept;
  [[nodiscard]] Int_16 abs(Int_16 value) noexcept;
  [[nodiscard]] Int_32 abs(Int_32 value) noexcept;
  [[nodiscard]] Int_64 abs(Int_64 value) noexcept;

  [[nodiscard]] Float_32 abs(Float_32 value) noexcept;
  [[nodiscard]] Float_64 abs(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 abs(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 abs(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 abs(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 abs(const PackedFloat4_256 &values) noexcept;
}
