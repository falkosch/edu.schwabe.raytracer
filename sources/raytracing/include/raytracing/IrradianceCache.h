#pragma once

#include "IrradianceRecord.h"

#include <unordered_map>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    // Irradiance caching (Ward et al. 1988): the irradiance of diffuse hits interpolated between records of it, in
    // place of their diffuse rays. A record i is valid at a point x of normal n where its error estimate
    // eps = |x - x_i| / R_i + 0.5 sqrt(1 - n . n_i) (half Ward's normal term) stays below the accuracy a and x doesn't
    // lie behind it (R_i capped at its maxRadius); it weighs 1 / eps - 1 / a, so that it fades out at the border of
    // its validity. The spectral contexts form sets of neighbouring hero wavelengths (a sub-sample's, which its pixels
    // take in turn), and each set has records of its own: a record keeps the context its irradiance is at, and a query
    // of another context of the set takes it at its own wavelengths, interpolated between the record's
    // (spectral::shiftWavelengths, a step of 50 nm apart). Where lamps' lines lie in narrow tents (a preview's, over
    // its pixel contexts' strata), that shift would smear a line over 50 nm (a laser's light x +0.014 and y -0.021
    // off, 5 % dark), and the records of the contexts whose tents hold it would light their surroundings in blotches:
    // there each record keeps the irradiance at every context of its set, each from its share of the rays traced at
    // that context (separatesContexts: 32 of a preview's 256), and a query takes its own context's, unshifted. The
    // records come in levels: each level has its own grid of
    // cells as large as the level's largest validity radius a R_i, so that a record lies in at most 8 cells and a query
    // reads one cell per level, 8 of its records at a time: a cell keeps their points, normals and radii component-wise
    // in lanes (RecordLanes). Each level clamps the radii by the neighbours', after Krivanek et al. 2006:
    // R_i <= (R_j + d) (1 + d / R_j), d = |x_i - x_j|, for every record j of the set, so that a record whose rays
    // misjudge its surroundings (a point in a seam whose rays pass through the other surface) can't spread far beyond
    // its neighbours. Their R_i <= R_j + d holds for the distance to the nearest surface; the harmonic mean also tells
    // how much of the view that surface fills: all of it, R_j away, at the record j, but about R_j / (R_j + d) of it
    // at the record i (an edge's share; a small object's falls faster, but by its square the clamp left halos around
    // a light's rim). Without that factor, records in gaps and beside frames, their radii a few pixels, shrank those
    // of the open surfaces around them below what the finest grid covers. The clamp takes the neighbours' own radii,
    // neither clamped nor bounded by spans of pixels. Adding records isn't thread-safe; interpolating is.
    class IrradianceCache
    {
    public:
        using SpectrumList = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>;

        // Records for the contextCount spectral contexts from contexts on, in sets of contextsPerSet (at most
        // spectral::SPECTRAL_SAMPLES; hero wavelengths within a step of their range's start); with separateContexts,
        // each record keeps the irradiance at every context of its set
        IrradianceCache(
            const SpectralContext* contexts, ASizeT contextCount, ASizeT contextsPerSet, Float accuracy,
            bool separateContexts = false
        );

        // The index of the spectral context, or one that has no records
        [[nodiscard]] ASizeT contextIndex(const SpectralContext* context) const noexcept;

        // Whether queries of the context of that index find records: the first contextCount ones, and the later
        // contexts of setContexts
        [[nodiscard]] bool hasRecords(ASizeT contextIndex) const noexcept;

        [[nodiscard]] ASizeT getContextCount() const noexcept;

        [[nodiscard]] ASizeT getContextsPerSet() const noexcept;

        // The spectral context of the index
        [[nodiscard]] const SpectralContext* context(ASizeT index) const noexcept;

        // Whether each record keeps the irradiance at every context of its set (addLevel's levelIrradiances), from
        // the rays traced at that context, and a query takes its own context's
        [[nodiscard]] bool separatesContexts() const noexcept;

        [[nodiscard]] ASizeT getSetCount() const noexcept;

        [[nodiscard]] Float getAccuracy() const noexcept;

        // The number of records of all contexts
        [[nodiscard]] ASizeT size() const noexcept;

        // Whether the records fit a frame of that many contexts in such sets (the hero wavelengths follow from them),
        // kept apart or not
        [[nodiscard]] bool fits(ASizeT contextCount, ASizeT contextsPerSet, bool separateContexts) const noexcept;

        // The next frame's contexts, of the same wavelengths: the records are kept between frames. laterContexts: how
        // many contexts after these take the records of those at their place modulo contextCount, at their own
        // wavelengths (the further rounds of adaptive sampling); none where the contexts are kept apart
        void setContexts(const SpectralContext* contexts, ASizeT laterContexts = 0) noexcept;

        // The irradiance at the point of the normal interpolated from the records of the context's set valid there
        // (at the context's wavelengths), and their coverage: the sum of their weights times the accuracy (1 for a
        // single record at half its validity radius); 0 where no record is valid (irradiance stays)
        [[nodiscard]] Float interpolate(
            ASizeT context, const Float4& position, const Float4& normal, spectral::Spectrum& irradiance
        ) const noexcept;

        // Adds a level of records, those of each set (records of radius 0 are skipped; the others of a context of the
        // set), and clamps the radii of the set's records by their neighbours'. With merge (records added to those
        // of earlier frames), a record goes into a grid there is whose cells are 1 to 4 times its validity radius,
        // and only the others get a new one: the grids, of which a query reads one cell each, don't grow with the
        // frames. Where the cache separates its contexts, levelIrradiances has the irradiances of each set's records at
        // its contexts, contextsPerSet per record in their order
        void addLevel(
            const std::vector<std::vector<IrradianceRecord>>& levelRecords, bool merge = false,
            const std::vector<SpectrumList>* levelIrradiances = nullptr
        );

    private:
        // 8 records of a cell, one per lane: their points, normals and valid radii, and their indices into the set's
        // records. Lanes without a record lie too far away to be valid anywhere.
        struct RecordLanes
        {
            static constexpr ASizeT Size = Float3x8::SIZE_SOA;

            Float3x8 positions;
            Float3x8 normals;
            Float8 radii;
            UInt_32 indices[Size];
            UInt_32 count;

            RecordLanes() noexcept;

            // Reads the lanes' records again (their radii shrink with each level)
            void read(const std::vector<IrradianceRecord>& setRecords) noexcept;
        };

        using CellRecords = std::vector<RecordLanes, AlignedAllocator<RecordLanes>>;

        // A cell as the queries find it: its key and its records' lanes (the map's)
        struct CellSlot
        {
            UInt_64 key;
            const RecordLanes* lanes;
            ASizeT count;
        };

        // A level's grid: the cell size and the records in each cell, which the records are placed in, and the cells
        // by their keys in an open-addressing table, which the queries read (the map's lookup took 0.3 to 1 % of a
        // render): a power of two of slots, at most half of them taken, a cell in the slot of its key's hash or in the
        // first free one after it
        struct Level
        {
            Float cellSize;
            std::unordered_map<UInt_64, CellRecords> cells;
            std::vector<CellSlot> slots;
            UInt_32 slotShift{};

            // Builds the table from the cells, once records were placed in them
            void index();

            // The lanes of the cell of the key and their count; nullptr where the level has no such cell
            [[nodiscard]] const RecordLanes* find(UInt_64 key, ASizeT& count) const noexcept;
        };

        const SpectralContext* contexts;
        ASizeT contextCount;
        ASizeT laterContexts{};
        ASizeT contextsPerSet;
        Float accuracy;
        bool separateContexts;

        // per set
        std::vector<std::vector<IrradianceRecord>> records;
        // per set, where the contexts are kept apart: each record's irradiance at the set's contexts
        std::vector<SpectrumList> contextIrradiances;
        std::vector<std::vector<Level>> levels;

        [[nodiscard]] static UInt_64 cellKey(const Int4& cell) noexcept;

        // Sets the records' clampedRadius: at most (R_j + d) (1 + d / R_j) for every other record j at the distance d;
        // those before first are clamped among each other already
        static void clampByNeighbours(std::vector<IrradianceRecord>& setRecords, ASizeT first);

        // Puts the record of that index into the level's cells its validity reaches
        void place(Level& level, const IrradianceRecord& record, ASizeT index) const;
    };
}
