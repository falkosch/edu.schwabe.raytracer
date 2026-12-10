#pragma once

#include <vectorization.h>

#include <functional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Directions towards an environment by its brightness, for an environment light's shadow rays: a grid of cells over
    // the azimuth and the height (the sine of the elevation: equal heights, equal solid angles), whatever the image's
    // projection, about as fine as the image (half as many rows as columns), each cell weighed by the environment's
    // mean luminance over directions spread in it times its solid angle. A cell by the weights, a direction evenly in
    // it: the density per solid angle is the cell's probability per its solid angle. The azimuth runs from -z towards
    // +x, the height from -y to +y.
    class EnvironmentSampler
    {
    public:
        // The fewest and the most columns of the grid: coarser images get no coarser grid, finer ones more directions
        // per cell instead
        static constexpr ASizeT MinColumns = 256;
        static constexpr ASizeT MaxColumns = 2048;

        // The environment's luminance towards a unit direction (called by several threads at once), and how many of its
        // image's texels a full turn takes where it is finest: a cell's directions, at least 4 x 2, leave none out
        explicit EnvironmentSampler(
            const std::function<Float(const Float4&)>& luminance, ASizeT texelsPerTurn = MinColumns
        );

        // The cells along the azimuth
        [[nodiscard]] ASizeT columnCount() const noexcept;

        // Whether the environment is black (nothing to sample)
        [[nodiscard]] bool black() const noexcept;

        // The directions of 8 samples for xi in [0, 1)^2, one per lane, and their densities per solid angle
        Float3x8 sample(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The densities per solid angle of 8 unit directions, and of one
        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept;
        [[nodiscard]] Float density(const Float4& direction) const noexcept;

        // The luminance of the irradiance on a surface facing the unit direction, without shadows: each cell's mean
        // luminance by the cosine at its center times its solid angle
        [[nodiscard]] Float irradiance(const Float4& normal) const noexcept;

    private:
        ASizeT columns;
        ASizeT rows;

        // where each row begins in the total weight (rows + 1: the last 1), where each cell begins in its row's
        // (columns + 1 per row), each cell's density per solid angle
        std::vector<Float> rowStarts;
        std::vector<Float> cellStarts;
        std::vector<Float> densities;
        // the cells' mean luminances summed
        Float total;
        bool empty;
    };
}
