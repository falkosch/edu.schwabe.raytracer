#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Vectors of three components as three arrays, read and written 8 at a time
    class LaneVectors
    {
    public:
        using Values = std::vector<Float, AlignedAllocator<Float, YMM_ALIGNMENT>>;

        void resize(ASizeT count);

        // The 8 vectors from the place on, a multiple of 8
        Float3x8 at(ASizeT place) const noexcept;
        void set(ASizeT place, const Float3x8& vectors) noexcept;

        // The vectors of the places
        Float3x8 gathered(const Int8& places) const noexcept;

        // One of them, w = 0
        [[nodiscard]] Float4 one(ASizeT place) const noexcept;
        void setOne(ASizeT place, const Float4& vector) noexcept;

    private:
        Values xs;
        Values ys;
        Values zs;
    };
}
