#pragma once

#include <cstdint>

namespace benchmarks
{
    // The time stamp counter, read once everything before it has been executed and before anything after it is
    // (LFENCE on either side: RDTSC alone is reordered with the code around it, which blurs short intervals by the
    // instructions still in flight, some hundred of them)
    [[nodiscard]] std::uint64_t timeStamp() noexcept;
}
