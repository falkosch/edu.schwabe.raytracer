#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // 32-bit lane shifts — per-lane
  [[nodiscard]] PackedInts_128 shiftLeft32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // 32-bit lane shifts — scalar uniform
  [[nodiscard]] PackedInts_128 shiftLeft32(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftLeft32(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft32(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft32(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, UInt_32 count) noexcept;

  // 64-bit lane shifts — per-lane
  [[nodiscard]] PackedInts_128 shiftLeft64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // 64-bit lane shifts — scalar uniform
  [[nodiscard]] PackedInts_128 shiftLeft64(const PackedInts_128 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftLeft64(const PackedInts_128 &a, UInt_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft64(const PackedInts_256 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft64(const PackedInts_256 &a, UInt_64 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, UInt_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, UInt_64 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, UInt_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, Int_64 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, UInt_64 count) noexcept;

  // Shifts of 8-bit and 16-bit lanes. As with the wider lanes, a count (as an unsigned number) of at least the lane's
  // width leaves 0, or the sign in every bit if the shift is arithmetic.

  // 8-bit lane shifts — per-lane
  [[nodiscard]] PackedInts_128 shiftLeft8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // 8-bit lane shifts — scalar uniform
  [[nodiscard]] PackedInts_128 shiftLeft8(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftLeft8(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft8(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft8(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, UInt_32 count) noexcept;

  // 16-bit lane shifts — per-lane
  [[nodiscard]] PackedInts_128 shiftLeft16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // 16-bit lane shifts — scalar uniform
  [[nodiscard]] PackedInts_128 shiftLeft16(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftLeft16(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft16(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftLeft16(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, UInt_32 count) noexcept;

  [[nodiscard]] PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, UInt_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, Int_32 count) noexcept;
  [[nodiscard]] PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, UInt_32 count) noexcept;
}
