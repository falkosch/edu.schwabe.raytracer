#include "vectorization/constants/values/half.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    template <>
    PackedFloat2_128 Half<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, Float_64{0.5}>();
    }

    template <>
    PackedFloat4_128 Half<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, Float_32{0.5}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 Half<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, Float_64{0.5}>();
    }

    template <>
    PackedFloat8_256 Half<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, Float_32{0.5}>();
    }
#endif

    template <>
    Float_32 Half<Float_32>() noexcept
    {
        return x(Half<PackedFloat4_128>());
    }

    template <>
    Float_64 Half<Float_64>() noexcept
    {
        return x(Half<PackedFloat2_128>());
    }
}
