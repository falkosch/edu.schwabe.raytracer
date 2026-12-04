#pragma once

#include "type.h"

#include "vectorization/swizzles/swizzle_256i.h"

namespace vectorization {
  // Swizzles both halves by the same indices within the half
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_ui32_8 swizzle(const v_ui32_8 &v) noexcept {
    static_assert(X < v_ui32_8::HALF_SIZE, "Index is out of range");
    static_assert(Y < v_ui32_8::HALF_SIZE, "Index is out of range");
    static_assert(Z < v_ui32_8::HALF_SIZE, "Index is out of range");
    static_assert(W < v_ui32_8::HALF_SIZE, "Index is out of range");
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return swizzle<X, Y, Z, W>(v.components);
#else
    return {
        {_mm_shuffle_epi32(v.components.lo, _MM_SHUFFLE(W, Z, Y, X)),
         _mm_shuffle_epi32(v.components.hi, _MM_SHUFFLE(W, Z, Y, X))}
    };
#endif
  }

  template <>
  v_ui32_8 swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(const v_ui32_8 &v) noexcept;

  v_ui32_8 xxxx(const v_ui32_8 &v) noexcept;
  v_ui32_8 yyyy(const v_ui32_8 &v) noexcept;
  v_ui32_8 zzzz(const v_ui32_8 &v) noexcept;
  v_ui32_8 wwww(const v_ui32_8 &v) noexcept;
  v_ui32_8 xxyy(const v_ui32_8 &v) noexcept;
  v_ui32_8 xyxy(const v_ui32_8 &v) noexcept;
  v_ui32_8 yyww(const v_ui32_8 &v) noexcept;
  v_ui32_8 zzww(const v_ui32_8 &v) noexcept;
  v_ui32_8 zwzw(const v_ui32_8 &v) noexcept;
}
