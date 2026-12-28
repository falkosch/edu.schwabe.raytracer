#include "vectorization/constants/values/not_a_number.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    // NaNs have all exponent bits set to 1.
    // Sign bit and fraction bits except MSB are usually undetermined.

    // Example: (Signed) Quiet NaN for Float_32 is 1111 1111 11xx xxxx xxxx xxxx xxxx xxxx
    // bits with x are undetermined

    template <>
    PackedFloat4_128 NotANumber<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, UInt_32{0xFFC00000}>();
    }

    template <>
    PackedFloat2_128 NotANumber<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, UInt_64{0xFFF8000000000000}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 NotANumber<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, UInt_64{0xFFF8000000000000}>();
    }

    template <>
    PackedFloat8_256 NotANumber<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, UInt_32{0xFFC00000}>();
    }
#endif

    template <>
    Float_32 NotANumber<Float_32>() noexcept
    {
        return x(NotANumber<PackedFloat4_128>());
    }

    template <>
    Float_64 NotANumber<Float_64>() noexcept
    {
        return x(NotANumber<PackedFloat2_128>());
    }
}
