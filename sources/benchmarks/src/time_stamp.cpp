#include "time_stamp.h"

#include <intrin.h>

namespace benchmarks
{
    std::uint64_t timeStamp() noexcept
    {
        _mm_lfence();
        const auto ticks = __rdtsc();
        _mm_lfence();
        return ticks;
    }
}
