#include "vectorization/functions/highest_lane.h"

#include "vectorization/constants/values/one.h"

namespace vectorization {
  ASizeT highestLane(const Int_32 laneBits) noexcept {
    // The lowest bit keeps the result at lane 0 when no bit is set.
    const auto bits = static_cast<UInt_32>(laneBits) | One<UInt_32>();
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    static constexpr ASizeT HIGHEST_BIT = sizeof(UInt_32) * 8 - 1;
    return HIGHEST_BIT - static_cast<ASizeT>(_lzcnt_u32(bits));
#elif defined(__GNUC__)
    static constexpr ASizeT HIGHEST_BIT = sizeof(UInt_32) * 8 - 1;
    return HIGHEST_BIT - static_cast<ASizeT>(__builtin_clz(bits));
#else
    // CPUs without AVX2 may not have lzcnt and then run it as bsr, which gives the bit's index instead.
    unsigned long index = 0;
    _BitScanReverse(&index, bits);
    return index;
#endif
  }
}
