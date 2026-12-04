#pragma once

#include "vectorization/architecture.h"

namespace vectorization
{
    [[nodiscard]] Int_32 sqr(Int_32 value) noexcept;
    [[nodiscard]] Int_64 sqr(Int_64 value) noexcept;

    [[nodiscard]] Float_32 sqr(Float_32 value) noexcept;
    [[nodiscard]] Float_64 sqr(Float_64 value) noexcept;

    [[nodiscard]] PackedFloat4_128 sqr(const PackedFloat4_128& values) noexcept;
    [[nodiscard]] PackedFloat2_128 sqr(const PackedFloat2_128& values) noexcept;

    [[nodiscard]] PackedFloat8_256 sqr(const PackedFloat8_256& values) noexcept;
    [[nodiscard]] PackedFloat4_256 sqr(const PackedFloat4_256& values) noexcept;
}
