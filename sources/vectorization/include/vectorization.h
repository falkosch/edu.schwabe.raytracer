#pragma once

#include "vectorization/architecture.h"

#include "vectorization/blends.h"
#include "vectorization/swizzles.h"

#include "vectorization/accessors.h"
#include "vectorization/swizzled_blends.h"

#include "vectorization/constants.h"

#include "vectorization/selects.h"

#include "vectorization/functions.h"

#include "vectorization/v_i8_16.h"
#include "vectorization/v_ui8_16.h"
#include "vectorization/v_i8_32.h"
#include "vectorization/v_ui8_32.h"
#include "vectorization/v_i16_8.h"
#include "vectorization/v_ui16_8.h"
#include "vectorization/v_i16_16.h"
#include "vectorization/v_ui16_16.h"

#include "vectorization/v_i32_2.h"
#include "vectorization/v_i32_3.h"
#include "vectorization/v_i32_4.h"
#include "vectorization/v_ui32_2.h"
#include "vectorization/v_ui32_3.h"
#include "vectorization/v_ui32_4.h"
#include "vectorization/v_i32_8.h"
#include "vectorization/v_ui32_8.h"
#include "vectorization/v_ui64_2.h"
#include "vectorization/v_i64_2.h"
#include "vectorization/v_i64_3.h"
#include "vectorization/v_i64_4.h"
#include "vectorization/v_i64_8.h"
#include "vectorization/v_ui64_3.h"
#include "vectorization/v_ui64_4.h"
#include "vectorization/v_ui64_8.h"

#include "vectorization/v_f64_2.h"
#include "vectorization/v_f64_4.h"
#include "vectorization/v_f64_8.h"

#include "vectorization/v_f32_2.h"
#include "vectorization/v_f32_3.h"
#include "vectorization/v_f64_3.h"
#include "vectorization/v_f32_4.h"
#include "vectorization/v_f32_8.h"

#include "vectorization/v_f32_3x4.h"
#include "vectorization/v_f32_3x8.h"
#include "vectorization/v_f32_4x4.h"
#include "vectorization/v_f32_4x8.h"
#include "vectorization/v_f64_3x4.h"
#include "vectorization/v_f64_3x8.h"
#include "vectorization/v_f64_4x4.h"
#include "vectorization/v_f64_4x8.h"

#include "vectorization/m_f32_4x4.h"
#include "vectorization/m_i32_4x4.h"
#include "vectorization/m_ui32_4x4.h"
#include "vectorization/m_f64_4x4.h"
#include "vectorization/m_i64_4x4.h"
#include "vectorization/m_ui64_4x4.h"

#include "vectorization/conversions.h"

#include "vectorization/api_type_definitions.h"
