#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Int_8 sign(Int_8 value) noexcept;
  [[nodiscard]] Int_16 sign(Int_16 value) noexcept;
  [[nodiscard]] Int_32 sign(Int_32 value) noexcept;
  [[nodiscard]] Int_64 sign(Int_64 value) noexcept;

  [[nodiscard]] Float_32 sign(Float_32 value) noexcept;
  [[nodiscard]] Float_64 sign(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 sign(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 sign(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 sign(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 sign(const PackedFloat4_256 &values) noexcept;
}
