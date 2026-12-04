#pragma once

#include "v_i8_16.h"
#include "v_ui8_16.h"
#include "v_i8_32.h"
#include "v_ui8_32.h"
#include "v_i16_8.h"
#include "v_ui16_8.h"
#include "v_i16_16.h"
#include "v_ui16_16.h"

#include "v_i32_2.h"
#include "v_i32_3.h"
#include "v_i32_4.h"
#include "v_i32_8.h"
#include "v_ui32_2.h"
#include "v_ui32_3.h"
#include "v_ui32_4.h"
#include "v_ui32_8.h"
#include "v_i64_2.h"
#include "v_ui64_2.h"

#include "v_f32_2.h"
#include "v_f32_3.h"
#include "v_f32_3x4.h"
#include "v_f32_3x8.h"
#include "v_f32_4.h"
#include "v_f32_4x4.h"
#include "v_f32_4x8.h"
#include "v_f32_8.h"

#include "v_f64_2.h"
#include "v_f64_3.h"
#include "v_f64_3x4.h"
#include "v_f64_3x8.h"
#include "v_f64_4x4.h"
#include "v_f64_4x8.h"
#include "v_i64_3.h"
#include "v_ui64_3.h"

#include "v_i64_8.h"
#include "v_ui64_8.h"
#include "v_f64_8.h"

#include "m_f32_4x4.h"
#include "m_i32_4x4.h"
#include "m_ui32_4x4.h"
#include "m_f64_4x4.h"
#include "m_i64_4x4.h"
#include "m_ui64_4x4.h"

namespace vectorization
{
    using Int2_8 = v_i32_2;
    using Int3_8 = v_i32_3;
    using Int4_8 = v_i32_4;
    using Int16_8 = v_i8_16;
    using Int32_8 = v_i8_32;
    using UInt2_8 = v_ui32_2;
    using UInt3_8 = v_ui32_3;
    using UInt4_8 = v_ui32_4;
    using UInt16_8 = v_ui8_16;
    using UInt32_8 = v_ui8_32;

    using Int2_16 = v_i32_2;
    using Int3_16 = v_i32_3;
    using Int4_16 = v_i32_4;
    using Int8_16 = v_i16_8;
    using Int16_16 = v_i16_16;
    using UInt2_16 = v_ui32_2;
    using UInt3_16 = v_ui32_3;
    using UInt4_16 = v_ui32_4;
    using UInt8_16 = v_ui16_8;
    using UInt16_16 = v_ui16_16;

    using Int2_32 = v_i32_2;
    using Int3_32 = v_i32_3;
    using Int4_32 = v_i32_4;
    using Int8_32 = v_i32_8;
    using UInt2_32 = v_ui32_2;
    using UInt3_32 = v_ui32_3;
    using UInt4_32 = v_ui32_4;
    using UInt8_32 = v_ui32_8;

    using Int2_64 = v_i64_2;
    using Int3_64 = v_i64_3;
    using Int4_64 = v_i64_4;
    using Int8_64 = v_i64_8;
    using UInt2_64 = v_ui64_2;
    using UInt3_64 = v_ui64_3;
    using UInt4_64 = v_ui64_4;
    using UInt8_64 = v_ui64_8;

    using Float2_32 = v_f32_2;
    using Float3_32 = v_f32_3;
    using Float4_32 = v_f32_4;
    using Float8_32 = v_f32_8;

    // Structures of arrays: the components of a vector times the vectors (lanes)
    using Float3x4_32 = v_f32_3x4;
    using Float3x8_32 = v_f32_3x8;
    using Float4x4_32 = v_f32_4x4;
    using Float4x8_32 = v_f32_4x8;

    using Float2_64 = v_f64_2;
    using Float3_64 = v_f64_3;
    using Float4_64 = v_f64_4;
    using Float8_64 = v_f64_8;

    using Float3x4_64 = v_f64_3x4;
    using Float3x8_64 = v_f64_3x8;
    using Float4x4_64 = v_f64_4x4;
    using Float4x8_64 = v_f64_4x8;

    // Architecture dependent size vector type

#ifdef ARCH_X64
    using Size2 = UInt2_64;
    using Size3 = UInt3_64;
    using Size4 = UInt4_64;
#else
    using Size2 = UInt2_32;
    using Size3 = UInt3_32;
    using Size4 = UInt4_32;
#endif

    // Shortcuts for the default precision vectors

#ifdef VECTORIZATION_HIGH_PRECISION

    using Int = Int_64;
    using UInt = UInt_64;
    using Bool = Bool_64;
    using Float = Float_64;

    using Int2 = Int2_64;
    using Int3 = Int3_64;
    using Int4 = Int4_64;
    using Int8 = Int8_64;

    using UInt2 = UInt2_64;
    using UInt3 = UInt3_64;
    using UInt4 = UInt4_64;
    using UInt8 = UInt8_64;

    using Float2 = Float2_64;
    using Float3 = Float3_64;
    using Float4 = Float4_64;
    using Float8 = Float8_64;

    using Float3x4 = Float3x4_64;
    using Float3x8 = Float3x8_64;
    using Float4x4 = Float4x4_64;
    using Float4x8 = Float4x8_64;

    using MUInt4x4 = m_ui64_4x4;
    using MInt4x4 = m_i64_4x4;
    using MFloat4x4 = m_f64_4x4;

#else

    using Int = Int_32;
    using UInt = UInt_32;
    using Bool = Bool_32;
    using Float = Float_32;

    using Int2 = Int2_32;
    using Int3 = Int3_32;
    using Int4 = Int4_32;
    using Int8 = Int8_32;

    using UInt2 = UInt2_32;
    using UInt3 = UInt3_32;
    using UInt4 = UInt4_32;
    using UInt8 = UInt8_32;

    using Float2 = Float2_32;
    using Float3 = Float3_32;
    using Float4 = Float4_32;
    using Float8 = Float8_32;

    using Float3x4 = Float3x4_32;
    using Float3x8 = Float3x8_32;
    using Float4x4 = Float4x4_32;
    using Float4x8 = Float4x8_32;

    using MUInt4x4 = m_ui32_4x4;
    using MInt4x4 = m_i32_4x4;
    using MFloat4x4 = m_f32_4x4;

#endif
}
