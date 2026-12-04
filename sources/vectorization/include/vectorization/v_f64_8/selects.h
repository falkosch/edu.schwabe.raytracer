#pragma once

#include "type.h"

namespace vectorization {
  v_f64_8 select(bool mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept;

  // Lane by lane: a lane of the mask is false if it is 0, true otherwise.
  v_f64_8 select(const v_f64_8::VectorBoolType &mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept;

  v_f64_8 select(const v_f64_8 &mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept;
}
