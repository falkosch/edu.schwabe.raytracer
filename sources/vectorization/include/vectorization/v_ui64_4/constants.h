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
#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/constants/values/two.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui64_4 Zero<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 One<v_ui64_4>() noexcept;
  template <>
  v_ui64_4 MaskAll<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskX<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskXY<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskXYZ<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskXYZW<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskY<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskYZ<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskYZW<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskZ<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskZW<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 MaskW<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 OneX<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 OneY<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 OneZ<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 OneW<v_ui64_4>() noexcept;

  template <>
  v_ui64_4 Two<v_ui64_4>() noexcept;
}
