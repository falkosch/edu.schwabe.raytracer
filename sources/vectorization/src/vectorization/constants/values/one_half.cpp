#include "vectorization/constants/values/one_half.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    template <>
    PackedFloat4_128 OneHalf<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, Float_32{1.5}>();
    }

    template <>
    PackedFloat2_128 OneHalf<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, Float_64{1.5}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 OneHalf<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, Float_64{1.5}>();
    }

    template <>
    PackedFloat8_256 OneHalf<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, Float_32{1.5}>();
    }
#endif

    template <>
    Float_32 OneHalf<Float_32>() noexcept
    {
        return x(OneHalf<PackedFloat4_128>());
    }

    template <>
    Float_64 OneHalf<Float_64>() noexcept
    {
        return x(OneHalf<PackedFloat2_128>());
    }
}
