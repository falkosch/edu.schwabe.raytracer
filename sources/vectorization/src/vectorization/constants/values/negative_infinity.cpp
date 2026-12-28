#include "vectorization/constants/values/negative_infinity.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

#include <limits>

namespace vectorization
{
    template <>
    PackedFloat2_128 NegativeInfinity<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, -std::numeric_limits<Float_64>::infinity()>();
    }

    template <>
    PackedFloat4_128 NegativeInfinity<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, -std::numeric_limits<Float_32>::infinity()>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 NegativeInfinity<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, -std::numeric_limits<Float_64>::infinity()>();
    }

    template <>
    PackedFloat8_256 NegativeInfinity<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, -std::numeric_limits<Float_32>::infinity()>();
    }
#endif

    template <>
    Float_32 NegativeInfinity<Float_32>() noexcept
    {
        return x(NegativeInfinity<PackedFloat4_128>());
    }

    template <>
    Float_64 NegativeInfinity<Float_64>() noexcept
    {
        return x(NegativeInfinity<PackedFloat2_128>());
    }
}
