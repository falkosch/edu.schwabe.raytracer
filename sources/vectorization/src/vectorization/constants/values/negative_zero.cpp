#include "vectorization/constants/values/negative_zero.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    template <>
    PackedFloat2_128 NegativeZero<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, -Float_64{0}>();
    }

    template <>
    PackedFloat4_128 NegativeZero<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, -Float_32{0}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 NegativeZero<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, -Float_64{0}>();
    }

    template <>
    PackedFloat8_256 NegativeZero<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, -Float_32{0}>();
    }
#endif

    template <>
    Float_32 NegativeZero<Float_32>() noexcept
    {
        return x(NegativeZero<PackedFloat4_128>());
    }

    template <>
    Float_64 NegativeZero<Float_64>() noexcept
    {
        return x(NegativeZero<PackedFloat2_128>());
    }
}
