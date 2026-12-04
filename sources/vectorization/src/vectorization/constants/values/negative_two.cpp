#include "vectorization/constants/values/negative_two.h"

#include "vectorization/constants/masks.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

#include <limits>

namespace vectorization
{
    template <>
    Int_8 NegativeTwo() noexcept
    {
        return Int_8{-2};
    }

    template <>
    Int_16 NegativeTwo() noexcept
    {
        return Int_16{-2};
    }

    template <>
    Int_32 NegativeTwo() noexcept
    {
        return Int_32{-2};
    }

    template <>
    Int_64 NegativeTwo() noexcept
    {
        return Int_64{-2};
    }

    template <>
    PackedFloat2_128 NegativeTwo<PackedFloat2_128>() noexcept
    {
        return _mm_castsi128_pd(
            _mm_slli_epi64(MaskAll<PackedInts_128>(), sizeof(Int_64) * std::numeric_limits<UInt_8>::digits - 2)
        );
    }

    template <>
    PackedFloat4_128 NegativeTwo<PackedFloat4_128>() noexcept
    {
        return _mm_castsi128_ps(
            _mm_slli_epi32(MaskAll<PackedInts_128>(), sizeof(Int_32) * std::numeric_limits<UInt_8>::digits - 2)
        );
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 NegativeTwo<PackedFloat4_256>() noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
        return _mm256_castsi256_pd(
            _mm256_slli_epi64(MaskAll<PackedInts_256>(), sizeof(Int_64) * std::numeric_limits<UInt_8>::digits - 2)
        );
#else
        const auto v = NegativeTwo<PackedFloat2_128>();
        return _mm256_set_m128d(v, v);
#endif
    }

    template <>
    PackedFloat8_256 NegativeTwo<PackedFloat8_256>() noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
        return _mm256_castsi256_ps(
            _mm256_slli_epi32(MaskAll<PackedInts_256>(), sizeof(Int_32) * std::numeric_limits<UInt_8>::digits - 2)
        );
#else
        const auto v = NegativeTwo<PackedFloat4_128>();
        return _mm256_set_m128(v, v);
#endif
    }
#endif

    template <>
    Float_32 NegativeTwo<Float_32>() noexcept
    {
        return x(NegativeTwo<PackedFloat4_128>());
    }

    template <>
    Float_64 NegativeTwo<Float_64>() noexcept
    {
        return x(NegativeTwo<PackedFloat2_128>());
    }
}
