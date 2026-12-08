#include "vectorization/functions/shift.h"

#include "vectorization/blends/blend_masked_256i.h"

#include <limits>

namespace vectorization {
  // The 32-bit lanes by a count each, before AVX2: scalar shifts of the stored lanes. One vector shift per lane's
  // count (the low quadword of a register), blended, took 4.1 cycles against 1.7 to 2.1 (AVX and SSE 4.2, MSVC
  // 19.52, i9-14900KF); the 64-bit lanes' two shifts are faster than their scalar ones (1.5 against 12 to 14).

  // -- shiftLeft32 per-lane --

  PackedInts_128 shiftLeft32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_sllv_epi32(a, b);
#else
    alignas(XMM_ALIGNMENT) UInt_32 va[4], vb[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(va), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(vb), b);
    for (int i = 0; i < 4; ++i)
      va[i] = (va[i] << (vb[i] & 31u)) & static_cast<UInt_32>(-static_cast<Int_32>(vb[i] < 32u));
    return ::_mm_load_si128(reinterpret_cast<const __m128i *>(va));
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sllv_epi32(a, b);
#else
    return _mm256_set_m128i(shiftLeft32(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
                            shiftLeft32(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftLeft32 scalar uniform --

  PackedInts_128 shiftLeft32(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_sll_epi32(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftLeft32(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftLeft32(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft32(const PackedInts_256 &a, const Int_32 count) noexcept {
    const auto shift = _mm_cvtsi32_si128(count);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sll_epi32(a, shift);
#else
    return _mm256_set_m128i(_mm_sll_epi32(_mm256_extractf128_si256(a, 1), shift),
                            _mm_sll_epi32(_mm256_castsi256_si128(a), shift));
#endif
  }

  PackedInts_256 shiftLeft32(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftLeft32(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightLogical32 per-lane --

  PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_srlv_epi32(a, b);
#else
    alignas(XMM_ALIGNMENT) UInt_32 va[4], vb[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(va), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(vb), b);
    for (int i = 0; i < 4; ++i)
      va[i] = (va[i] >> (vb[i] & 31u)) & static_cast<UInt_32>(-static_cast<Int_32>(vb[i] < 32u));
    return ::_mm_load_si128(reinterpret_cast<const __m128i *>(va));
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srlv_epi32(a, b);
#else
    return _mm256_set_m128i(
        shiftRightLogical32(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightLogical32(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftRightLogical32 scalar uniform --

  PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_srl_epi32(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftRightLogical32(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightLogical32(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, const Int_32 count) noexcept {
    const auto shift = _mm_cvtsi32_si128(count);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srl_epi32(a, shift);
#else
    return _mm256_set_m128i(_mm_srl_epi32(_mm256_extractf128_si256(a, 1), shift),
                            _mm_srl_epi32(_mm256_castsi256_si128(a), shift));
#endif
  }

  PackedInts_256 shiftRightLogical32(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightLogical32(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightArithmetic32 per-lane --

  PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_srav_epi32(a, b);
#else
    alignas(XMM_ALIGNMENT) Int_32 va[4];
    alignas(XMM_ALIGNMENT) UInt_32 vb[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(va), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(vb), b);
    for (int i = 0; i < 4; ++i)
      va[i] = va[i] >> (vb[i] < 32u ? vb[i] : 31u);
    return ::_mm_load_si128(reinterpret_cast<const __m128i *>(va));
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srav_epi32(a, b);
#else
    return _mm256_set_m128i(
        shiftRightArithmetic32(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightArithmetic32(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftRightArithmetic32 scalar uniform --

  PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_sra_epi32(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftRightArithmetic32(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic32(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, const Int_32 count) noexcept {
    const auto shift = _mm_cvtsi32_si128(count);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sra_epi32(a, shift);
#else
    return _mm256_set_m128i(_mm_sra_epi32(_mm256_extractf128_si256(a, 1), shift),
                            _mm_sra_epi32(_mm256_castsi256_si128(a), shift));
#endif
  }

  PackedInts_256 shiftRightArithmetic32(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic32(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftLeft64 per-lane --

  PackedInts_128 shiftLeft64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_sllv_epi64(a, b);
#else
    // one shift per lane's count (the low quadword of the count's register), blended
    return _mm_blend_epi16(_mm_sll_epi64(a, b), _mm_sll_epi64(a, _mm_srli_si128(b, 8)), 0b11110000);
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sllv_epi64(a, b);
#else
    return _mm256_set_m128i(shiftLeft64(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
                            shiftLeft64(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftLeft64 scalar uniform --

  PackedInts_128 shiftLeft64(const PackedInts_128 &a, const Int_64 count) noexcept {
    return _mm_sll_epi64(a, _mm_cvtsi64_si128(count));
  }

  PackedInts_128 shiftLeft64(const PackedInts_128 &a, const UInt_64 count) noexcept {
    return shiftLeft64(a, static_cast<Int_64>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft64(const PackedInts_256 &a, const Int_64 count) noexcept {
    const auto shift = _mm_cvtsi64_si128(count);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sll_epi64(a, shift);
#else
    return _mm256_set_m128i(_mm_sll_epi64(_mm256_extractf128_si256(a, 1), shift),
                            _mm_sll_epi64(_mm256_castsi256_si128(a), shift));
#endif
  }

  PackedInts_256 shiftLeft64(const PackedInts_256 &a, const UInt_64 count) noexcept {
    return shiftLeft64(a, static_cast<Int_64>(count));
  }
#endif

  // -- shiftRightLogical64 per-lane --

  PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_srlv_epi64(a, b);
#else
    return _mm_blend_epi16(_mm_srl_epi64(a, b), _mm_srl_epi64(a, _mm_srli_si128(b, 8)), 0b11110000);
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srlv_epi64(a, b);
#else
    return _mm256_set_m128i(
        shiftRightLogical64(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightLogical64(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftRightLogical64 scalar uniform --

  PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, const Int_64 count) noexcept {
    return _mm_srl_epi64(a, _mm_cvtsi64_si128(count));
  }

  PackedInts_128 shiftRightLogical64(const PackedInts_128 &a, const UInt_64 count) noexcept {
    return shiftRightLogical64(a, static_cast<Int_64>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, const Int_64 count) noexcept {
    const auto shift = _mm_cvtsi64_si128(count);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srl_epi64(a, shift);
#else
    return _mm256_set_m128i(_mm_srl_epi64(_mm256_extractf128_si256(a, 1), shift),
                            _mm_srl_epi64(_mm256_castsi256_si128(a), shift));
#endif
  }

  PackedInts_256 shiftRightLogical64(const PackedInts_256 &a, const UInt_64 count) noexcept {
    return shiftRightLogical64(a, static_cast<Int_64>(count));
  }
#endif

  // -- shiftRightArithmetic64 per-lane (no intrinsic before AVX-512VL) --

  // The logical shift with the sign filled in: m is the sign bit where the shift put it, (x ^ m) - m extends it
  // upwards. A count of 64 or more (as an unsigned number) fills with the sign, as a shift by 63.

  PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto last = _mm_set1_epi64x(63);
    const auto beyond = _mm_or_si128(_mm_cmpgt_epi64(b, last), _mm_cmpgt_epi64(_mm_setzero_si128(), b));
    const auto counts = _mm_blendv_epi8(b, last, beyond);
    const auto sign = shiftRightLogical64(_mm_set1_epi64x(std::numeric_limits<Int_64>::min()), counts);
    return _mm_sub_epi64(_mm_xor_si128(shiftRightLogical64(a, counts), sign), sign);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto last = _mm256_set1_epi64x(63);
    const auto beyond = _mm256_or_si256(_mm256_cmpgt_epi64(b, last), _mm256_cmpgt_epi64(_mm256_setzero_si256(), b));
    const auto counts = _mm256_blendv_epi8(b, last, beyond);
    const auto sign = _mm256_srlv_epi64(_mm256_set1_epi64x(std::numeric_limits<Int_64>::min()), counts);
    return _mm256_sub_epi64(_mm256_xor_si256(_mm256_srlv_epi64(a, counts), sign), sign);
#else
    return _mm256_set_m128i(
        shiftRightArithmetic64(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightArithmetic64(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)));
#endif
  }
#endif

  // -- shiftRightArithmetic64 scalar uniform (no intrinsic before AVX-512VL) --

  PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, const Int_64 count) noexcept {
    const auto shift = _mm_cvtsi64_si128(static_cast<UInt_64>(count) < 64u ? count : Int_64{63});
    const auto sign = _mm_srl_epi64(_mm_set1_epi64x(std::numeric_limits<Int_64>::min()), shift);
    return _mm_sub_epi64(_mm_xor_si128(_mm_srl_epi64(a, shift), sign), sign);
  }

  PackedInts_128 shiftRightArithmetic64(const PackedInts_128 &a, const UInt_64 count) noexcept {
    return shiftRightArithmetic64(a, static_cast<Int_64>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, const Int_64 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto shift = _mm_cvtsi64_si128(static_cast<UInt_64>(count) < 64u ? count : Int_64{63});
    const auto sign = _mm256_srl_epi64(_mm256_set1_epi64x(std::numeric_limits<Int_64>::min()), shift);
    return _mm256_sub_epi64(_mm256_xor_si256(_mm256_srl_epi64(a, shift), sign), sign);
#else
    return _mm256_set_m128i(shiftRightArithmetic64(_mm256_extractf128_si256(a, 1), count),
                            shiftRightArithmetic64(_mm256_castsi256_si128(a), count));
#endif
  }

  PackedInts_256 shiftRightArithmetic64(const PackedInts_256 &a, const UInt_64 count) noexcept {
    return shiftRightArithmetic64(a, static_cast<Int_64>(count));
  }
#endif

  // -- 16-bit lanes --

  // Only AVX-512 shifts 16-bit lanes by a count each. AVX2 shifts them in their 32-bit lanes: the even ones in the
  // lower half, the odd ones in the upper half, each with nothing next to it that the shift could carry over. Without
  // AVX2 the shifts by 1, 2, 4, 8 (and 16) are blended by the bits of the counts.

#if VECTORIZATION_INTRINSICS_LEVEL < VECTORIZATION_AVX2
  namespace {
    // shifted in the 16-bit lanes whose count has the given bit, a in the others
    PackedInts_128 blendByCountBit16(
        const PackedInts_128 &a, const PackedInts_128 &shifted, const PackedInts_128 &counts, const short bit
    ) noexcept {
      const auto bits = _mm_set1_epi16(bit);
      return _mm_blendv_epi8(a, shifted, _mm_cmpeq_epi16(_mm_and_si128(counts, bits), bits));
    }
  }
#endif

  // -- shiftLeft16 per-lane --

  PackedInts_128 shiftLeft16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto even = _mm_sllv_epi32(a, _mm_blend_epi16(b, _mm_setzero_si128(), 0b10101010));
    const auto odd = _mm_sllv_epi32(_mm_blend_epi16(a, _mm_setzero_si128(), 0b01010101), _mm_srli_epi32(b, 16));
    return _mm_blend_epi16(even, odd, 0b10101010);
#else
    const auto counts = _mm_min_epu16(b, _mm_set1_epi16(16));
    auto result = a;
    result = blendByCountBit16(result, _mm_slli_epi16(result, 1), counts, 1);
    result = blendByCountBit16(result, _mm_slli_epi16(result, 2), counts, 2);
    result = blendByCountBit16(result, _mm_slli_epi16(result, 4), counts, 4);
    result = blendByCountBit16(result, _mm_slli_epi16(result, 8), counts, 8);
    result = blendByCountBit16(result, _mm_slli_epi16(result, 16), counts, 16);
    return result;
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto even = _mm256_sllv_epi32(a, _mm256_blend_epi16(b, _mm256_setzero_si256(), 0b10101010));
    const auto odd =
        _mm256_sllv_epi32(_mm256_blend_epi16(a, _mm256_setzero_si256(), 0b01010101), _mm256_srli_epi32(b, 16));
    return _mm256_blend_epi16(even, odd, 0b10101010);
#else
    return _mm256_set_m128i(
        shiftLeft16(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftLeft16(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftLeft16 scalar uniform --

  PackedInts_128 shiftLeft16(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_sll_epi16(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftLeft16(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftLeft16(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft16(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sll_epi16(a, _mm_cvtsi32_si128(count));
#else
    return _mm256_set_m128i(
        shiftLeft16(_mm256_extractf128_si256(a, 1), count), shiftLeft16(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftLeft16(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftLeft16(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightLogical16 per-lane --

  PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto zero = _mm_setzero_si128();
    const auto even = _mm_srlv_epi32(_mm_blend_epi16(a, zero, 0b10101010), _mm_blend_epi16(b, zero, 0b10101010));
    const auto odd = _mm_srlv_epi32(a, _mm_srli_epi32(b, 16));
    return _mm_blend_epi16(even, odd, 0b10101010);
#else
    const auto counts = _mm_min_epu16(b, _mm_set1_epi16(16));
    auto result = a;
    result = blendByCountBit16(result, _mm_srli_epi16(result, 1), counts, 1);
    result = blendByCountBit16(result, _mm_srli_epi16(result, 2), counts, 2);
    result = blendByCountBit16(result, _mm_srli_epi16(result, 4), counts, 4);
    result = blendByCountBit16(result, _mm_srli_epi16(result, 8), counts, 8);
    result = blendByCountBit16(result, _mm_srli_epi16(result, 16), counts, 16);
    return result;
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto zero = _mm256_setzero_si256();
    const auto even =
        _mm256_srlv_epi32(_mm256_blend_epi16(a, zero, 0b10101010), _mm256_blend_epi16(b, zero, 0b10101010));
    const auto odd = _mm256_srlv_epi32(a, _mm256_srli_epi32(b, 16));
    return _mm256_blend_epi16(even, odd, 0b10101010);
#else
    return _mm256_set_m128i(
        shiftRightLogical16(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightLogical16(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftRightLogical16 scalar uniform --

  PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_srl_epi16(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftRightLogical16(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightLogical16(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srl_epi16(a, _mm_cvtsi32_si128(count));
#else
    return _mm256_set_m128i(
        shiftRightLogical16(_mm256_extractf128_si256(a, 1), count),
        shiftRightLogical16(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftRightLogical16(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightLogical16(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightArithmetic16 per-lane --

  PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto signExtendedEven = _mm_srai_epi32(_mm_slli_epi32(a, 16), 16);
    const auto even = _mm_srav_epi32(signExtendedEven, _mm_blend_epi16(b, _mm_setzero_si128(), 0b10101010));
    const auto odd = _mm_srav_epi32(a, _mm_srli_epi32(b, 16));
    return _mm_blend_epi16(even, odd, 0b10101010);
#else
    const auto counts = _mm_min_epu16(b, _mm_set1_epi16(15));
    auto result = a;
    result = blendByCountBit16(result, _mm_srai_epi16(result, 1), counts, 1);
    result = blendByCountBit16(result, _mm_srai_epi16(result, 2), counts, 2);
    result = blendByCountBit16(result, _mm_srai_epi16(result, 4), counts, 4);
    result = blendByCountBit16(result, _mm_srai_epi16(result, 8), counts, 8);
    return result;
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto signExtendedEven = _mm256_srai_epi32(_mm256_slli_epi32(a, 16), 16);
    const auto even = _mm256_srav_epi32(signExtendedEven, _mm256_blend_epi16(b, _mm256_setzero_si256(), 0b10101010));
    const auto odd = _mm256_srav_epi32(a, _mm256_srli_epi32(b, 16));
    return _mm256_blend_epi16(even, odd, 0b10101010);
#else
    return _mm256_set_m128i(
        shiftRightArithmetic16(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightArithmetic16(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftRightArithmetic16 scalar uniform --

  PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, const Int_32 count) noexcept {
    return _mm_sra_epi16(a, _mm_cvtsi32_si128(count));
  }

  PackedInts_128 shiftRightArithmetic16(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic16(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sra_epi16(a, _mm_cvtsi32_si128(count));
#else
    return _mm256_set_m128i(
        shiftRightArithmetic16(_mm256_extractf128_si256(a, 1), count),
        shiftRightArithmetic16(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftRightArithmetic16(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic16(a, static_cast<Int_32>(count));
  }
#endif

  // -- 8-bit lanes --

  // There are no 8-bit shifts: the lanes are shifted in their 16-bit lanes, the even ones in the lower byte, the odd
  // ones in the upper byte.

  namespace {
    // The lower bytes of the 16-bit lanes of even, the upper ones of odd
    [[nodiscard]] PackedInts_128 joinBytes(const PackedInts_128 &even, const PackedInts_128 &odd) noexcept {
      return _mm_blendv_epi8(odd, even, _mm_set1_epi16(0x00FF));
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    [[nodiscard]] PackedInts_256 joinBytes(const PackedInts_256 &even, const PackedInts_256 &odd) noexcept {
      return blendMasked(odd, even, _mm256_set1_epi16(0x00FF));
    }
#endif
  }

  // -- shiftLeft8 per-lane --

  PackedInts_128 shiftLeft8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    const auto even = shiftLeft16(a, _mm_and_si128(b, lowerBytes));
    const auto odd = shiftLeft16(_mm_andnot_si128(lowerBytes, a), _mm_srli_epi16(b, 8));
    return joinBytes(even, odd);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    const auto even = shiftLeft16(a, _mm256_and_si256(b, lowerBytes));
    const auto odd = shiftLeft16(_mm256_andnot_si256(lowerBytes, a), _mm256_srli_epi16(b, 8));
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftLeft8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftLeft8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftLeft8 scalar uniform --

  PackedInts_128 shiftLeft8(const PackedInts_128 &a, const Int_32 count) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    const auto even = shiftLeft16(a, count);
    const auto odd = shiftLeft16(_mm_andnot_si128(lowerBytes, a), count);
    return joinBytes(even, odd);
  }

  PackedInts_128 shiftLeft8(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftLeft8(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftLeft8(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    const auto even = shiftLeft16(a, count);
    const auto odd = shiftLeft16(_mm256_andnot_si256(lowerBytes, a), count);
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftLeft8(_mm256_extractf128_si256(a, 1), count), shiftLeft8(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftLeft8(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftLeft8(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightLogical8 per-lane --

  PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    const auto even = shiftRightLogical16(_mm_and_si128(a, lowerBytes), _mm_and_si128(b, lowerBytes));
    const auto odd = shiftRightLogical16(a, _mm_srli_epi16(b, 8));
    return joinBytes(even, odd);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    const auto even = shiftRightLogical16(_mm256_and_si256(a, lowerBytes), _mm256_and_si256(b, lowerBytes));
    const auto odd = shiftRightLogical16(a, _mm256_srli_epi16(b, 8));
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftRightLogical8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightLogical8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftRightLogical8 scalar uniform --

  PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, const Int_32 count) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    const auto even = shiftRightLogical16(_mm_and_si128(a, lowerBytes), count);
    const auto odd = shiftRightLogical16(a, count);
    return joinBytes(even, odd);
  }

  PackedInts_128 shiftRightLogical8(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightLogical8(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    const auto even = shiftRightLogical16(_mm256_and_si256(a, lowerBytes), count);
    const auto odd = shiftRightLogical16(a, count);
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftRightLogical8(_mm256_extractf128_si256(a, 1), count), shiftRightLogical8(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftRightLogical8(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightLogical8(a, static_cast<Int_32>(count));
  }
#endif

  // -- shiftRightArithmetic8 per-lane --

  PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    // the even lanes are shifted in the upper byte as well, where their sign is the 16-bit lane's
    const auto even = _mm_srli_epi16(shiftRightArithmetic16(_mm_slli_epi16(a, 8), _mm_and_si128(b, lowerBytes)), 8);
    const auto odd = shiftRightArithmetic16(a, _mm_srli_epi16(b, 8));
    return joinBytes(even, odd);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    // the even lanes are shifted in the upper byte as well, where their sign is the 16-bit lane's
    const auto even =
        _mm256_srli_epi16(shiftRightArithmetic16(_mm256_slli_epi16(a, 8), _mm256_and_si256(b, lowerBytes)), 8);
    const auto odd = shiftRightArithmetic16(a, _mm256_srli_epi16(b, 8));
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftRightArithmetic8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1)),
        shiftRightArithmetic8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b))
    );
#endif
  }
#endif

  // -- shiftRightArithmetic8 scalar uniform --

  PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, const Int_32 count) noexcept {
    // the even lanes are shifted in the upper byte as well, where their sign is the 16-bit lane's
    const auto even = _mm_srli_epi16(shiftRightArithmetic16(_mm_slli_epi16(a, 8), count), 8);
    const auto odd = shiftRightArithmetic16(a, count);
    return joinBytes(even, odd);
  }

  PackedInts_128 shiftRightArithmetic8(const PackedInts_128 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic8(a, static_cast<Int_32>(count));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    // the even lanes are shifted in the upper byte as well, where their sign is the 16-bit lane's
    const auto even = _mm256_srli_epi16(shiftRightArithmetic16(_mm256_slli_epi16(a, 8), count), 8);
    const auto odd = shiftRightArithmetic16(a, count);
    return joinBytes(even, odd);
#else
    return _mm256_set_m128i(
        shiftRightArithmetic8(_mm256_extractf128_si256(a, 1), count),
        shiftRightArithmetic8(_mm256_castsi256_si128(a), count)
    );
#endif
  }

  PackedInts_256 shiftRightArithmetic8(const PackedInts_256 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic8(a, static_cast<Int_32>(count));
  }
#endif
}
