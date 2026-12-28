#include "vectorization/constants/values/one.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization
{
    template <>
    bool One() noexcept
    {
        return true;
    }

    template <>
    Int_8 One() noexcept
    {
        return Int_8{1};
    }

    template <>
    UInt_8 One() noexcept
    {
        return UInt_8{1};
    }

    template <>
    Int_16 One() noexcept
    {
        return Int_16{1};
    }

    template <>
    UInt_16 One() noexcept
    {
        return UInt_16{1};
    }

    template <>
    Int_32 One() noexcept
    {
        return Int_32{1};
    }

    template <>
    UInt_32 One() noexcept
    {
        return UInt_32{1};
    }

    template <>
    Int_64 One() noexcept
    {
        return Int_64{1};
    }

    template <>
    UInt_64 One() noexcept
    {
        return UInt_64{1};
    }

    template <>
    PackedFloat2_128 One<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, Float_64{1}>();
    }

    template <>
    PackedFloat4_128 One<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, Float_32{1}>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 One<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, Float_64{1}>();
    }

    template <>
    PackedFloat8_256 One<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, Float_32{1}>();
    }
#endif

    template <>
    Float_32 One<Float_32>() noexcept
    {
        return x(One<PackedFloat4_128>());
    }

    template <>
    Float_64 One<Float_64>() noexcept
    {
        return x(One<PackedFloat2_128>());
    }
}
