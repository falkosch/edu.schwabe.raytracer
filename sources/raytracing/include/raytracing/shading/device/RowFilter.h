#pragma once

#include "SignalPlane.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Makes the rows of a plane into others, each the weighed sum of some of them (the weights' sum is 1): a blur, or
    // more or fewer rows. The rows beyond the first and the last are these
    class RowFilter
    {
    public:
        // As many rows, each a Gaussian's mean of those around it (the deviation in rows)
        [[nodiscard]] static RowFilter blur(ASizeT rows, Float deviation);

        // Fewer rows (at least one): each the mean of those that it covers, by how much of them it covers
        [[nodiscard]] static RowFilter average(ASizeT rows, ASizeT fewer);

        // More rows, linear between those there are
        [[nodiscard]] static RowFilter interpolate(ASizeT rows, ASizeT more);

        [[nodiscard]] SignalPlane operator()(const SignalPlane& plane) const;

    private:
        // the rows that go into each, their numbers and weights one after the other
        ASizeT taps;
        std::vector<ASizeT> sources;
        std::vector<Float> weights;

        RowFilter(ASizeT taps, ASizeT targets);

        void set(ASizeT target, ASizeT tap, std::ptrdiff_t source, ASizeT rows, Float weight) noexcept;
    };
}
