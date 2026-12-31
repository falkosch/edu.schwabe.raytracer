#pragma once

#include "HeightGrid.h"

#include <vectorization.h>

#include <tuple>
#include <utility>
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

            // The order of those between the same trees: the lowest, else the first one
            [[nodiscard]] bool isBefore(const Pass& other) const noexcept
            {
                return std::tie(height, far, near) < std::tie(other.height, other.far, other.near);
            }
        };

        // The lowest pass between each two trees among those added: a table by the trees' numbers
        class LowestPasses
        {
        public:
            struct Entry
            {
                UInt_64 trees;
                Pass pass;
            };

            LowestPasses();

            void add(Int farTree, Int nearTree, const Pass& pass);

            // Those kept, by their trees' numbers, and an empty table (it keeps its memory)
            [[nodiscard]] const std::vector<Entry>& takeSorted();

        private:
            std::vector<Entry> entries;
            std::vector<Entry> kept;
            ASizeT count{};

            // The entry of the trees, or the free one where they belong
            [[nodiscard]] static Entry& find(std::vector<Entry>& table, UInt_64 trees) noexcept;
        };

        // A part of a tree of rivers that lies in one block of rows: the points of it in the order, the last one
        // downstream first, each after the one its water runs to
        struct Branch
        {
            UInt_32 first;
            UInt_32 end;
        };

        ASizeT columns;
        ASizeT rows;
        ASizeT stride;
        Float cellArea;
        Float seaDistance;
        // where each point's water runs to: the neighbour steepest down, from a lake's lowest point to beyond its pass,
        // at the sides and past the columns the point itself
        Indices receivers;
        // Where it ends without the lakes' passes: the last point downstream, and the table the search leaps to; after
        // that a point's neighbours upstream as a list: the first one that runs to it, and the next that runs where it
        // does
        Indices ends;
        Indices leaps;
        // the tree of rivers each point belongs to: 0 for those that reach a side, then the lakes from 1 on
        Indices basins;
        // The points by block of rows and branch, the branch of each, and how many points' water drains through each
        std::vector<UInt_32> order;
        std::vector<UInt_32> branchOf;
        std::vector<UInt_32> drained;
        // The branches, those that end in the sea first, then those that run into these, and so on: where each of these
        // steps upstream begins (and the last ends). The branches of a step don't depend on one another
        std::vector<Branch> branches;
        std::vector<ASizeT> steps;
        // The passes per block of rows, and all of them. (Kept from step to step like all else here: new memory for
        // them took longer than the search, as the system hands it out page by page to one thread at a time)
        std::vector<LowestPasses> lowestPasses;
        std::vector<Pass> passes;
        // where the passes of each tree on their near side begin among these, and those still open
        std::vector<UInt_32> firstPasses;
        std::vector<UInt_32> passesByTree;
        std::vector<std::pair<Float, UInt_32>> openPasses;
        // the lakes' lowest points and how high each stands before it runs over, by their number
        std::vector<Int> lakes;
        std::vector<Float> levels;

        void rise(HeightGrid& grid, const HeightGrid& uplift, Float time) const;

        void findReceivers(const HeightGrid& grid);

        // Fills lakes, ends and basins; false where there are no lakes
        [[nodiscard]] bool findLakes();

        // Fills passes: those out of the lakes, by blocks of rows
        void findPasses(const HeightGrid& grid);

        // Sends each lake's water over its lowest pass on the way to a side, and fills levels
        void drainLakes();

        // Raises the ground below the lakes' levels by that share of its depth
        void siltUp(HeightGrid& grid, Float share) const;

        // Fills order, branches and steps
        void sortUpstream();

        // Fills drained
        void sumDrained();

        void wearDown(HeightGrid& grid, Float strength, Float steepest) const;

        // Calls the function with each branch of a step upstream, by all threads where it has many
        template <typename Function>
        void forEachBranch(ASizeT step, const Function& function) const;
    };
}
