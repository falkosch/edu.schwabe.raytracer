#pragma once

#include "../common/LaneBlocks.h"

#include <vectorization.h>

#include <functional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Directions towards an environment by its brightness, for an environment light's shadow rays: cells of equal
    // solid angles all over the sphere, whatever the image's projection, about as many as the image has texels: rings
    // of equal height around the y axis, 4 cells in those at the poles and 8 more in each towards the horizon. Each
    // cell is weighed by the environment's mean luminance over directions spread in it. A cell by the weights (a ring
    // by the one coordinate of a sample, a cell of it by the other), a direction evenly in it: the density per solid
    // angle is the cell's probability per its solid angle.
    //
    // Peaks: a few cells far brighter than the others that hold a good share of the light (a sun in an image) are kept
    // apart from the rest. By one distribution over all cells, how many of a hit's few samples reach the sun depends
    // on the sample sequence, and its light with it; a light takes a fixed share of its samples from the peaks
    // (samplePeaks) and the others from the rest (sampleRest), and may light by the peaks' irradiance (peakIrradiance)
    // times the lit fraction of their samples, as a directional light does. The density of a direction stays the one
    // function of all cells (density, sample), which the rays that find the environment weigh by.
    class EnvironmentSampler
    {
    public:
        // The fewest and the most columns of the grid (how fine it is: a quarter as many rings per hemisphere, half
        // their square cells): coarser images get no coarser grid, finer ones more directions per cell instead
        static constexpr ASizeT MinColumns = 256;
        static constexpr ASizeT MaxColumns = 2048;

        // Peaks are the cells brighter than PeakRatio times the mean cell and the cells beside them brighter than
        // HaloRatio times it, at most MaxPeakCells of them (the brightest), where they hold at least 1 / MinPeakShare
        // of the light (one of 16 samples)
        static constexpr ASizeT PeakRatio = 256;
        static constexpr ASizeT HaloRatio = 4;
        static constexpr ASizeT MaxPeakCells = 64;
        static constexpr ASizeT MinPeakShare = 16;

        // A value per peak
        using PeakValues = LaneBlocks<MaxPeakCells>;

        // The environment's luminance towards a unit direction (called by several threads at once), and how many of its
        // image's texels a full turn takes where it is finest: a cell's directions, at least 2 x 4, leave none out
        explicit EnvironmentSampler(
            const std::function<Float(const Float4&)>& luminance, ASizeT texelsPerTurn = MinColumns
        );

        // The grid's columns: the texels per turn it stands for, an even number within MinColumns and MaxColumns
        [[nodiscard]] ASizeT columnCount() const noexcept;

        // Whether the environment is black (nothing to sample)
        [[nodiscard]] bool black() const noexcept;

        // The environment's luminance averaged over all directions
        [[nodiscard]] Float meanLuminance() const noexcept;

        // The directions of 8 samples for xi in [0, 1)^2, one per lane, and their densities per solid angle
        Float3x8 sample(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // Whether it keeps peaks apart, and their share of the light
        [[nodiscard]] bool hasPeaks() const noexcept;
        [[nodiscard]] Float peakShare() const noexcept;

        // The directions of 8 samples among the peaks, and among the other cells (all cells without peaks), each by
        // the brightness within its part, with the densities that density() gives (of all cells: a part's own is that
        // per the part's share of the light); peaks: the samples' peaks (whole numbers)
        Float3x8 samplePeaks(const Float8& xiX, const Float8& xiY, Float8& densities, Float8& peaks) const noexcept;
        Float3x8 sampleRest(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The luminance of the peaks' irradiance on a surface with the unit shading normal, seen from the side of
        // the unit surface normal, without shadows: each peak's light by the cosine at its light's middle; cosines:
        // those cosines (0 for the peaks the surface doesn't see)
        Float peakIrradiance(const Float4& normal, const Float4& surfaceNormal, PeakValues& cosines) const noexcept;

        // The densities per solid angle of 8 unit directions, and of one
        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept;
        [[nodiscard]] Float density(const Float4& direction) const noexcept;

        // The densities of 8 unit directions as density gives them, but 0 in the peaks' cells: what sampleRest takes
        // its directions by (per the rest's share of the light), for directions that weren't sampled by it
        [[nodiscard]] Float8 restDensity(const Float3x8& directions) const noexcept;

        // The luminance of the irradiance on a surface facing the unit direction, without shadows: each cell's mean
        // luminance by the cosine at its center times its solid angle
        [[nodiscard]] Float irradiance(const Float4& normal) const noexcept;

    private:
        ASizeT columns;
        // the rings from a pole to the horizon
        ASizeT hemisphereRings;

        // where each ring begins in the total weight (from +y down; one more, the last 1), where each cell begins in
        // its ring's (a ring's cells and one more, ring after ring), each cell's density per solid angle (ring after
        // ring)
        std::vector<Float> ringStarts;
        std::vector<Float> cellStarts;
        std::vector<Float> densities;
        // the same with 0 for the peaks' cells (empty without peaks: the densities are the rest's)
        std::vector<Float> densitiesOfRest;
        // the cells' mean luminances summed
        Float total;
        bool empty;

        // The peaks: where each begins in their summed weight (their count + 1, the last 1), their rings and their
        // cells in them (whole numbers, as floats for the gathers), their share of the total; in blocks of 8 the
        // middles of their light (unit directions) and their mean luminances times their solid angle (0 in the lanes
        // beyond the last)
        std::vector<Float> peakStarts;
        std::vector<Float> peakRings;
        std::vector<Float> peakCells;
        Float share;
        std::vector<Float3x8> peakDirections;
        std::vector<Float8> peakLights;
    };
}
