#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The image as square tiles of tileSize pixels per side (RaytraceParameters::tileSize, at least 1), row by row
    // from the image's first pixel; the last tiles of a row and the last row end at the image's border. The threads
    // of a render take the tiles one at a time, in the order of a spiral from the image's center (the middle of the
    // image is done first).
    class ImageTiles
    {
    public:
        ImageTiles(const Size2& resolution, Size2::ValueType tileSize);

        [[nodiscard]] int count() const noexcept;

        // The tile's first pixel
        [[nodiscard]] Size2 startOf(int tile) const noexcept;

        // The pixels per row and the rows of the tile that starts there
        [[nodiscard]] Size2 extentOf(const Size2& start) const noexcept;

        // The tile at the position (0 to count() - 1) of the spiral from the center tile outwards
        [[nodiscard]] int spiralTile(int position) const noexcept;

    private:
        Size2 resolution;
        Size2::ValueType tileSize;
        // tiles per row, rows of tiles
        Size2 tiles;
        // the tiles in the spiral's order
        std::vector<int> spiral;
    };
}
