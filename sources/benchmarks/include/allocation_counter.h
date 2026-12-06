#pragma once

#include <cstdint>

namespace benchmarks
{
    // The bytes that the program's operator new hands out and that operator delete takes back while counting is on
    // (the sizes asked for, without the heap's own overhead): what a structure built in between holds. Off by default,
    // when the operators cost nothing extra.
    void startCountingAllocations() noexcept;

    void stopCountingAllocations() noexcept;

    // The bytes allocated and not freed since counting started
    [[nodiscard]] std::int64_t allocatedBytes() noexcept;
}
