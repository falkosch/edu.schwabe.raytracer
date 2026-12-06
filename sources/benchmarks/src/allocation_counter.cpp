#include "allocation_counter.h"

#include <atomic>
#include <cstdlib>
#include <malloc.h>
#include <new>

namespace
{
    std::atomic<bool> counting{false};
    std::atomic<std::int64_t> bytes{0};

    void count(const std::int64_t change) noexcept
    {
        if (counting.load(std::memory_order_relaxed))
        {
            bytes.fetch_add(change, std::memory_order_relaxed);
        }
    }
}

namespace benchmarks
{
    void startCountingAllocations() noexcept
    {
        bytes.store(0);
        counting.store(true);
    }

    void stopCountingAllocations() noexcept
    {
        counting.store(false);
    }

    std::int64_t allocatedBytes() noexcept
    {
        return bytes.load();
    }
}

// The replacements of the global operators: the CRT's array, sized and nothrow forms call these (exceptions are off, a
// failed allocation aborts)
void* operator new(const std::size_t size)
{
    auto* const block = std::malloc(size == 0 ? 1 : size);
    if (!block)
    {
        std::abort();
    }
    count(static_cast<std::int64_t>(_msize(block)));
    return block;
}

void operator delete(void* const block) noexcept
{
    if (block)
    {
        count(-static_cast<std::int64_t>(_msize(block)));
        std::free(block);
    }
}

void* operator new(const std::size_t size, const std::align_val_t alignment)
{
    const auto bytesAligned = static_cast<std::size_t>(alignment);
    auto* const block = _aligned_malloc(size == 0 ? 1 : size, bytesAligned);
    if (!block)
    {
        std::abort();
    }
    count(static_cast<std::int64_t>(_aligned_msize(block, bytesAligned, 0)));
    return block;
}

void operator delete(void* const block, const std::align_val_t alignment) noexcept
{
    if (block)
    {
        count(-static_cast<std::int64_t>(_aligned_msize(block, static_cast<std::size_t>(alignment), 0)));
        _aligned_free(block);
    }
}
