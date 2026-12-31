/*
 * Includes the required types, and defines useful constants and base functions.
 */

#pragma once

#include "compiler_definitions.h"

#include <cstddef>
#include <new>
#include <type_traits>

namespace vectorization
{
    struct Alignments
    {
        static constexpr std::size_t ARCH = ARCH_ALIGNMENT;
        static constexpr std::size_t X86 = X86_ALIGNMENT;
        static constexpr std::size_t MM = MM_ALIGNMENT;
        static constexpr std::size_t XMM = XMM_ALIGNMENT;
        static constexpr std::size_t YMM = YMM_ALIGNMENT;
        static constexpr std::size_t ZMM = ZMM_ALIGNMENT;
        static constexpr std::size_t Best = BEST_ALIGNMENT;
    };

    void free(void*& data) noexcept;

    void free(void*& data, const std::nothrow_t& nothrow) noexcept;

    [[nodiscard]] void* alloc(std::size_t size) noexcept;

    [[nodiscard]] void* alloc(std::size_t size, const std::nothrow_t& nothrow) noexcept;

    [[nodiscard]] void* alloc(std::size_t size, std::align_val_t alignment) noexcept;

    [[nodiscard]] void* alloc(std::size_t size, std::align_val_t alignment, const std::nothrow_t& nothrow) noexcept;

    [[nodiscard]] void* alloc(std::size_t size, std::size_t alignment) noexcept;

    [[nodiscard]] void* alloc(std::size_t size, std::size_t alignment, const std::nothrow_t& nothrow) noexcept;

    // Asks a constructor to leave its lanes as they are in memory, for a value that is written before it is read
    struct Uninitialized
    {
    };

    // Aligned for T, and to LeastAlignment at least: an array of scalars that is loaded and stored as whole vectors
    // needs these' (AlignedAllocator<Float, YMM_ALIGNMENT>). MSVC's code tolerates it where that is missing, clang's
    // crashes
    template <class T, std::size_t LeastAlignment = 1>
    struct AlignedAllocator
    {
        // typedefs required by xmemory
        using value_type = T;
        using pointer = T*;
        using size_type = std::size_t;
        using is_always_equal = std::true_type;

        // (allocator_traits rebinds templates of types alone by itself)
        template <class U>
        struct rebind
        {
            using other = AlignedAllocator<U, LeastAlignment>;
        };

        AlignedAllocator() noexcept = default;

        template <class U>
        explicit(false) AlignedAllocator(const AlignedAllocator<U, LeastAlignment>& /*unused*/) noexcept
        {
        }

        template <class U>
        [[nodiscard]] bool operator==(const AlignedAllocator<U, LeastAlignment>& /*unused*/) const noexcept
        {
            return true;
        }

        template <class U>
        [[nodiscard]] bool operator!=(const AlignedAllocator<U, LeastAlignment>& /*unused*/) const noexcept
        {
            return false;
        }

        [[nodiscard]] static constexpr std::size_t elementAlignment() noexcept
        {
            return LeastAlignment > __alignof(T) ? LeastAlignment : __alignof(T);
        }

        [[nodiscard]] static pointer allocate(const size_type arrayLength)
        {
            if (arrayLength == 0)
            {
                return nullptr;
            }
            if (constexpr auto maxLength = static_cast<size_type>(-1) / sizeof(T); arrayLength > maxLength)
            {
                throw std::bad_array_new_length();
            }

            void* allocated = vectorization::alloc(sizeof(T) * arrayLength, elementAlignment());

            if (allocated == nullptr)
            {
                throw std::bad_alloc();
            }

            return static_cast<pointer>(allocated);
        }

        static void deallocate(pointer allocated, const size_type /*unused*/) noexcept
        {
            if (allocated != nullptr)
            {
                auto vp = reinterpret_cast<void*>(allocated);
                vectorization::free(vp);
            }
        }

        // templated alloc
        [[nodiscard]] static pointer allocElements(const size_type arrayLength, const size_type alignment) noexcept
        {
            return static_cast<pointer const>(vectorization::alloc(sizeof(T) * arrayLength, alignment));
        }

        [[nodiscard]] static pointer allocElements(const size_type arrayLength) noexcept
        {
            return allocElements(arrayLength, elementAlignment());
        }
    };
}
