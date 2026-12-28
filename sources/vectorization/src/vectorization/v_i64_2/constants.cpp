#include "vectorization/v_i64_2.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  v_i64_2 MaskAll<v_i64_2>() noexcept {
    return MaskAll<v_i64_2::PackedType>();
  }

  template <>
  v_i64_2 MaskX<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, ~UInt_64{0}, true, false>();
  }

  template <>
  v_i64_2 MaskY<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, ~UInt_64{0}, false, true>();
  }

  template <>
  v_i64_2 MaskXY<v_i64_2>() noexcept {
    return MaskAll<v_i64_2>();
  }

  template <>
  v_i64_2 Zero<v_i64_2>() noexcept {
    return Zero<v_i64_2::PackedType>();
  }

  template <>
  v_i64_2 One<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, Int_64{1}>();
  }

  template <>
  v_i64_2 NegativeOne<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, Int_64{-1}>();
  }

  template <>
  v_i64_2 OneX<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, Int_64{1}, true, false>();
  }

  template <>
  v_i64_2 OneY<v_i64_2>() noexcept {
    return packedConstant<v_i64_2::PackedType, Int_64{1}, false, true>();
  }
}
