#pragma once

#include <vectorization.h>

#include <cassert>
#include <limits>
#include <utility>

namespace raytracer
{
    using namespace vectorization;

    // Up to Size values in an array of blocks of 8 lanes: read and written 8 at a time (block) by the code that
    // computes them in lanes, and one by one (operator[]) by the code that walks them in order. Zeros unless built
    // as Uninitialized, which is for arrays whose every lane is written before it is read: debug builds fill those
    // with NaN, so that a lane read too early shows.
    template <ASizeT Size>
    struct LaneBlocks
    {
        static_assert(Size % Float8::SIZE == 0);

        static constexpr ASizeT SIZE = Size;

        Float8 blocks[Size / Float8::SIZE];

        LaneBlocks() noexcept = default;

        explicit LaneBlocks(const Uninitialized uninitialized) noexcept
            : LaneBlocks(uninitialized, std::make_index_sequence<Size / Float8::SIZE>())
        {
#ifndef NDEBUG
            for (auto& block : blocks)
            {
                block = Float8(std::numeric_limits<Float>::quiet_NaN());
            }
#endif
        }

        [[nodiscard]] Float& operator[](const ASizeT index) noexcept
        {
            assert(index < Size);
            return blocks[index / Float8::SIZE][index % Float8::SIZE];
        }

        [[nodiscard]] const Float& operator[](const ASizeT index) const noexcept
        {
            assert(index < Size);
            return blocks[index / Float8::SIZE][index % Float8::SIZE];
        }

        // The 8 values from the index on, a multiple of 8
        [[nodiscard]] Float8& block(const ASizeT first) noexcept
        {
            assert(first % Float8::SIZE == 0 && first < Size);
            return blocks[first / Float8::SIZE];
        }

        [[nodiscard]] const Float8& block(const ASizeT first) const noexcept
        {
            assert(first % Float8::SIZE == 0 && first < Size);
            return blocks[first / Float8::SIZE];
        }

        // The values one after the other, for a gather by their indices
        [[nodiscard]] const Float* data() const noexcept
        {
            return &blocks[0][Zero<ASizeT>()];
        }

    private:
        template <std::size_t... Indices>
        LaneBlocks(const Uninitialized uninitialized, std::index_sequence<Indices...> /*indices*/) noexcept
            : blocks{((void)Indices, Float8(uninitialized))...}
        {
        }
    };
}
