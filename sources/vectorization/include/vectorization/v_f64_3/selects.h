#pragma once

#include "type.h"

namespace vectorization {
  v_f64_3 select(bool mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept;
  v_f64_3 select(const v_f64_3::VectorBoolType &mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept;
  v_f64_3 select(const v_f64_3 &mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept;
}
