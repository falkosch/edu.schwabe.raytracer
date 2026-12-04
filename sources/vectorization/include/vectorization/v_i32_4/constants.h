#pragma once

#include "type.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/constants/masks/mask_w.h"
#include "vectorization/constants/masks/mask_x.h"
#include "vectorization/constants/masks/mask_xy.h"
#include "vectorization/constants/masks/mask_xyz.h"
#include "vectorization/constants/masks/mask_xyzw.h"
#include "vectorization/constants/masks/mask_y.h"
#include "vectorization/constants/masks/mask_yz.h"
#include "vectorization/constants/masks/mask_yzw.h"
#include "vectorization/constants/masks/mask_z.h"
#include "vectorization/constants/masks/mask_zw.h"

#include "vectorization/constants/values/negative_one.h"
#include "vectorization/constants/values/negative_two.h"
#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_i32_4 MaskAll<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskX<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskXY<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskXYZ<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskXYZW<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskY<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskYZ<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskYZW<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskZ<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskZW<v_i32_4>() noexcept;

  template <>
  v_i32_4 MaskW<v_i32_4>() noexcept;

  template <>
  v_i32_4 OneX<v_i32_4>() noexcept;

  template <>
  v_i32_4 OneY<v_i32_4>() noexcept;

  template <>
  v_i32_4 OneZ<v_i32_4>() noexcept;

  template <>
  v_i32_4 OneW<v_i32_4>() noexcept;

  template <>
  v_i32_4 Zero<v_i32_4>() noexcept;

  template <>
  v_i32_4 One<v_i32_4>() noexcept;

  template <>
  v_i32_4 Two<v_i32_4>() noexcept;

  template <>
  v_i32_4 NegativeOne<v_i32_4>() noexcept;

  template <>
  v_i32_4 NegativeTwo<v_i32_4>() noexcept;
}
