#pragma once

#include "type.h"

namespace vectorization {
  // Lane by lane: lane i of the result is onTrue's vector where lane i of the mask is true, onFalse's otherwise
  v_f64_3x8 select(const v_f64_3x8::VectorBoolType &mask, const v_f64_3x8 &onTrue, const v_f64_3x8 &onFalse) noexcept;
}
