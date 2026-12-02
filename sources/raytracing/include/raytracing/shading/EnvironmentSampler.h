#pragma once

#include <vectorization.h>

#include <functional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Directions towards an environment by its brightness, for an environment light's shadow rays: a grid of Columns
    // x Rows cells over the azimuth and the height (the sine of the elevation: equal heights, equal solid angles),
    // whatever the image's projection, each cell weighed by the environment's mean luminance over SubSamples x
    // SubSamples directions in it times its solid angle. A cell by the weights, a direction evenly in it: the density
    // per solid angle is the cell's probability per its solid angle. The azimuth runs from -z towards +x, the height
    // from -y to +y.
    class EnvironmentSampler
    {
    public:
        static constexpr ASizeT Columns = 256;
        static constexpr ASizeT Rows = 128;
        static constexpr ASizeT SubSamples = 4;

        // The environment's luminance towards a unit direction
        explicit EnvironmentSampler(const std::function<Float(const Float4&)>& luminance);

        // Whether the environment is black (nothing to sample)
        bool black() const noexcept;

        // The directions of 8 samples for xi in [0, 1)^2, one per lane, and their densities per solid angle
        Float3x8 sample(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The densities per solid angle of 8 unit directions, and of one
        Float8 density(const Float3x8& directions) const noexcept;
        Float density(const Float4& direction) const noexcept;

    private:
        // where each row begins in the total weight (Rows + 1: the last 1), where each cell begins in its row's (Columns
        // + 1 per row), each cell's density per solid angle
        std::vector<Float> rowStarts;
        std::vector<Float> cellStarts;
        std::vector<Float> densities;
        bool empty;
    };
}
