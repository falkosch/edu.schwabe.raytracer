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
#include "vectorization/constants/values/negative_two.h"
#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/constants/values/two.h"

#include "vectorization/constants/values/negative_one.h"
#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_i64_4 Zero<v_i64_4>() noexcept;

  template <>
  v_i64_4 One<v_i64_4>() noexcept;

  template <>
  v_i64_4 NegativeOne<v_i64_4>() noexcept;
  template <>
  v_i64_4 MaskAll<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskX<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskXY<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskXYZ<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskXYZW<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskY<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskYZ<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskYZW<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskZ<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskZW<v_i64_4>() noexcept;

  template <>
  v_i64_4 MaskW<v_i64_4>() noexcept;

  template <>
  v_i64_4 OneX<v_i64_4>() noexcept;

  template <>
  v_i64_4 OneY<v_i64_4>() noexcept;

  template <>
  v_i64_4 OneZ<v_i64_4>() noexcept;

  template <>
  v_i64_4 OneW<v_i64_4>() noexcept;

  template <>
  v_i64_4 Two<v_i64_4>() noexcept;

  template <>
  v_i64_4 NegativeTwo<v_i64_4>() noexcept;
}
