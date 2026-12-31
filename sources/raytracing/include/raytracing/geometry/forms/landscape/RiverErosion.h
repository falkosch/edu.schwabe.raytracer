#pragma once

#include "HeightGrid.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // Rivers that wear a rising ground down: the stream power law, dh/dt = u - k sqrt(A) s with the ground's uplift u,
    // the area A that drains through a point and its slope s downstream (Cordonnier et al. 2016, "Large Scale Terrain
    // Generation from Tectonic Uplift and Fluvial Erosion", with m = 1/2 and n = 1: k times the time has no unit, so a
    // landscape wears down alike whatever its size and its grid). A step takes any length of time: the heights are
    // solved from the river mouths up, each by the one its water runs to (Braun and Willett 2013). Lakes run over at
    // their lowest pass and silt up. From the sides the rivers run on to the sea at the height 0, a quarter of the
    // shorter side away. The same with every compiler and any number of threads.
    class RiverErosion
    {
    public:
        // For grids of that one's points
        explicit RiverErosion(const HeightGrid& grid);

        // One step: the ground rises by the uplift (0 or more, a height per point) times the time, then the rivers wear
        // it down, strength: k times the time. From a point to the one its water runs to, the ground is no steeper than
        // steepest (rise over run; infinity: any slope)
        void step(HeightGrid& grid, const HeightGrid& uplift, Float time, Float strength, Float steepest);

    private:
        using Indices = std::vector<Int, AlignedAllocator<Int, YMM_ALIGNMENT>>;

        // A pass between two trees of rivers: over it, the lake that far belongs to runs over to near
        struct Pass
        {
            Float height;
            Int far;
            Int near;
        };

        ASizeT columns;
        ASizeT rows;
        ASizeT stride;
        Float cellArea;
        Float seaDistance;
        // where each point's water runs to: the neighbour steepest down, from a lake's lowest point to beyond its pass,
        // at the sides and past the columns the point itself
        Indices receivers;
        // where it ends without the lakes' passes: the last point downstream, and the table the search leaps to
        Indices ends;
        Indices leaps;
        // the tree of rivers each point belongs to: 0 for those that reach a side, then the lakes from 1 on
        Indices basins;
        // how many points' water runs to each
        std::vector<UInt_32> donors;
        // the points, each before the one its water runs to
        std::vector<UInt_32> order;
        // the area that drains through each
        HeightGrid::Values areas;
        // the lakes' lowest points and how high each stands before it runs over, by their number
        std::vector<Int> lakes;
        std::vector<Float> levels;

        void rise(HeightGrid& grid, const HeightGrid& uplift, Float time) const;

        void findReceivers(const HeightGrid& grid);

        // Fills lakes, ends and basins; false where there are no lakes
        [[nodiscard]] bool findLakes();

        // The passes out of the lakes, row after row
        [[nodiscard]] std::vector<Pass> findPasses(const HeightGrid& grid) const;

        // Sends each lake's water over its lowest pass on the way to a side, and fills levels
        void drainLakes(const std::vector<Pass>& passes);

        // Raises the ground below the lakes' levels by that share of its depth
        void siltUp(HeightGrid& grid, Float share) const;

        void sortDownstream();

        void sumAreas();

        void wearDown(HeightGrid& grid, Float strength, Float steepest) const;
    };
}
