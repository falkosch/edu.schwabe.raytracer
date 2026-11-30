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

        int count() const;

        // The tile's first pixel
        Size2 startOf(int tile) const;

        // The pixels per row and the rows of the tile that starts there
        Size2 extentOf(const Size2& start) const;

        // The tile at the position (0 to count() - 1) of the spiral from the center tile outwards
        int spiralTile(int position) const;

    private:
        Size2 resolution;
        Size2::ValueType tileSize;
        // tiles per row, rows of tiles
        Size2 tiles;
        // the tiles in the spiral's order
        std::vector<int> spiral;
    };
}
