#pragma once

#include "SharedTiles.h"
#include "WavePatches.h"

#include <vectorization.h>

#include <array>
#include <memory>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // The net of light that a lamp throws through the waves of some water on what lies below: how much more or less of
    // it than through still water arrives at a point, 1 on average. Each wave is a lens, whose crests gather the light
    // and whose troughs spread it. The waves' surface as a grid of patches, each patch's light bent by its slope and
    // laid down on the plane of a depth, where the neighbours' overlap or part (Yuksel and Keyser 2009, "Fast real-time
    // caustics from height fields"); as tiles by the depth and by levels of detail, filled as the rays ask for them
    // (SharedTiles). A tile's place is where the light goes through the still water: so the net keeps its place from
    // depth to depth, and the depths between two of them lie between their tiles
    class CausticNet final
    {
    public:
        // patches: the water's waves; level: the height of the still water; eta: the refraction index above it per the
        // water's; light: one that isn't in or right over the water (reaches)
        CausticNet(
            std::shared_ptr<WavePatches> patches, Float level, Float eta, const LightInfo& light
        ) noexcept;

        // Whether a light comes through the water's surface from far enough above it
        [[nodiscard]] static bool reaches(const LightInfo& light, Float level, const WaterWaves& waves) noexcept;

        // Whether it is the net of the same water and light
        [[nodiscard]] bool sameAs(const CausticNet& other) const noexcept;

        // The light at a point of the scene per that through still water, as the mean over a width around it: what a
        // ray sees of it (the scene's units). 1 above the still water
        [[nodiscard]] Float at(const Float4& point, Float width) noexcept;

        // How many tiles there are
        [[nodiscard]] ASizeT size() const noexcept;

    private:
        // A level's cells are twice as wide as those of the waves' patches that it is made of: each of its nodes takes
        // the light of four pieces of water
        static constexpr ASizeT Levels = WavePatches::Levels - 1;

        [[nodiscard]] Float cellOf(ASizeT level) const noexcept;

        // The light at the nodes of a grid
        struct Tile
        {
            static constexpr ASizeT Cells = 64;
            static constexpr ASizeT RowSize = Cells + 1;

            Float light[RowSize * RowSize];
        };

        // Where on the still water the light goes in that arrives at a place (x, z) of a depth
        template <typename Lanes>
        void entryOf(const Lanes& x, const Lanes& z, Float depth, Lanes& entryX, Lanes& entryZ) const noexcept;

        // The same for the light that comes through a place of the waves: its position, the height from the still
        // water, and the surface's slope there; and how much light a piece of level water of that place takes up there
        template <typename Lanes>
        [[nodiscard]] Lanes sendThrough(
            const Lanes& x, const Lanes& height, const Lanes& z, const Lanes& slopeX, const Lanes& slopeZ, Float depth,
            Lanes& entryX, Lanes& entryZ
        ) const noexcept;

        // The light at a place of the still water, at a depth, from a level's tiles
        [[nodiscard]] Float ofLevel(ASizeT level, Float entryX, Float entryZ, Float depth) noexcept;
        [[nodiscard]] Float ofLayer(ASizeT level, UInt_32 layer, Float entryX, Float entryZ) noexcept;

        void fill(const TileKey& key, Tile& tile) const noexcept;

        std::shared_ptr<WavePatches> patches;
        Float level;
        Float eta;
        // the unit vector towards a distant light, or a lamp's place with its height over the still water
        bool distant;
        Float4 light;
        // its diameter as the light in the water shows it: per the depth, a lamp's also per its distance
        Float diameter;
        // How far still water shifts a distant light per depth, against where it comes from
        Float shiftX{};
        Float shiftZ{};
        // by how much a slope shifts the light where it lands, per depth
        Float bending;
        // By level: how far the waves' slopes throw the light at most per depth, how far along an axis those of the
        // waves that it doesn't have spread it (the deviation), how wide a cell must be at least for a tile to take in
        // both, and how far apart the layers of tiles lie
        std::array<Float, Levels> throws;
        std::array<Float, Levels> spreads;
        std::array<Float, Levels> coarsest;
        std::array<Float, Levels> spacing;
        // from this level on no waves are left
        ASizeT still{};
        SharedTiles<Tile> tiles;
    };
}
