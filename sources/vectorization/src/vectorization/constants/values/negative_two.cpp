#include "vectorization/constants/values/negative_two.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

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
        return packedConstant<PackedFloat2_128, Float_64{-2}>();
    }

    template <>
    PackedFloat4_128 NegativeTwo<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, Float_32{-2}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 NegativeTwo<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, Float_64{-2}>();
    }

    template <>
    PackedFloat8_256 NegativeTwo<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, Float_32{-2}>();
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
