#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // One number per pixel, in blocks of 8 lanes: each row starts a block, and the lanes beyond its last pixel mean
    // nothing
    class SignalPlane
    {
    public:
        SignalPlane(ASizeT width, ASizeT height);

        [[nodiscard]] ASizeT getWidth() const noexcept;
        [[nodiscard]] ASizeT getHeight() const noexcept;

        // The blocks of a row
        [[nodiscard]] ASizeT getBlocks() const noexcept;
        [[nodiscard]] Float8* row(ASizeT index) noexcept;
        [[nodiscard]] const Float8* row(ASizeT index) const noexcept;

        // Rows as columns: what filters rows filters columns this way
        [[nodiscard]] SignalPlane transposed() const;

    private:
        ASizeT width;
        ASizeT height;
        ASizeT blocks;
        std::vector<Float8> values;
    };
}
