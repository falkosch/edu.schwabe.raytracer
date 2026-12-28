#include "vectorization/constants/values/two.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    template <>
    Int_8 Two() noexcept
    {
        return Int_8{2};
    }

    template <>
    UInt_8 Two() noexcept
    {
        return UInt_8{2};
    }

    template <>
    Int_16 Two() noexcept
    {
        return Int_16{2};
    }

    template <>
    UInt_16 Two() noexcept
    {
        return UInt_16{2};
    }

    template <>
    Int_32 Two() noexcept
    {
        return Int_32{2};
    }

    template <>
    UInt_32 Two() noexcept
    {
        return UInt_32{2};
    }

    template <>
    Int_64 Two() noexcept
    {
        return Int_64{2};
    }

    template <>
    UInt_64 Two() noexcept
    {
        return UInt_64{2};
    }

    template <>
    PackedFloat4_128 Two<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, Float_32{2}>();
    }

    template <>
    PackedFloat2_128 Two<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, Float_64{2}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 Two<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, Float_64{2}>();
    }

    template <>
    PackedFloat8_256 Two<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, Float_32{2}>();
    }
#endif

    template <>
    Float_32 Two<Float_32>() noexcept
    {
        return x(Two<PackedFloat4_128>());
    }

    template <>
    Float_64 Two<Float_64>() noexcept
    {
        return x(Two<PackedFloat2_128>());
    }
}
