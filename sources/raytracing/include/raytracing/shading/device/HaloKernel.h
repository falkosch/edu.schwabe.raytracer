#pragma once

#include "SignalPlane.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The halo that an image intensifier has around a bright light. Of the electrons that fly from the photocathode to
    // the channel plate some hit its face beside the channels and bounce off; the field brings them back, to a channel
    // elsewhere, where they count as light. One that keeps the share e of its energy and leaves at the angle a to the
    // normal lands 2 g e sin(2 a) from there, g the gap that the field spans: at most twice the gap, however bright the
    // light. With angles by Lambert's cosine and shares spread evenly the electrons per area are arccos(r) / (2 pi r),
    // r the distance per the farthest: a disc that is brighter towards its middle, as measured (Chrzanowski et al.
    // 2026, "Accuracy of measurement of signal-to-noise ratio of image intensifier tubes", fig. 2)
    class HaloKernel
    {
    public:
        // Up to which distance the electrons land, in pixels (0 or more)
        explicit HaloKernel(Float radius);

        // How many rows and columns away it reaches; 0: all within its pixel
        [[nodiscard]] ASizeT getReach() const noexcept;

        // The share of the electrons of a pixel that land in the one so many columns and rows away
        [[nodiscard]] Float weight(ASizeT columns, ASizeT rows) const noexcept;

        // The share of what every pixel has goes to those around it by the kernel. Beyond its edges the plane goes on
        // as it is there
        [[nodiscard]] SignalPlane scatter(const SignalPlane& plane, Float share) const;

    private:
        ASizeT reach;
        // a quarter of it, row by row (it is the same all around)
        std::vector<Float> weights;
    };
}
