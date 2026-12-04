#include "raytracing/ImageTiles.h"
#include "../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The tiles of a grid of columns x rows on a square spiral from the grid's center: runs of 1, 1, 2, 2, 3, 3,
        // ... tiles to the right, down, left and up, without the tiles outside the grid
        [[nodiscard]] std::vector<int> spiralOrder(const int columns, const int rows)
        {
            auto order = std::vector<int>();
            order.reserve(static_cast<size_t>(columns) * static_cast<size_t>(rows));
            auto column = (columns - 1) / 2;
            auto row = (rows - 1) / 2;
            auto stepColumn = 1;
            auto stepRow = 0;
            for (auto run = 1; static_cast<int>(order.size()) < columns * rows; ++run)
            {
                // two runs of each length
                for (auto turn = 0; turn < 2; ++turn)
                {
                    for (auto step = 0; step < run; ++step)
                    {
                        if (column >= 0 && column < columns && row >= 0 && row < rows)
                        {
                            order.push_back(column + row * columns);
                        }
                        column += stepColumn;
                        row += stepRow;
                    }
                    // a quarter turn: right, down, left, up
                    const auto previousStepColumn = stepColumn;
                    stepColumn = -stepRow;
                    stepRow = previousStepColumn;
                }
            }
            return order;
        }
    }

    ImageTiles::ImageTiles(const Size2& resolutionIn, const Size2::ValueType tileSizeIn)
        : resolution(resolutionIn), tileSize(max(One<Size2::ValueType>(), tileSizeIn)),
          tiles((resolutionIn - One<Size2>()) / Size2(tileSize) + One<Size2>()),
          spiral(spiralOrder(static_cast<int>(x(tiles)), static_cast<int>(y(tiles))))
    {
    }

    int ImageTiles::count() const noexcept
    {
        return static_cast<int>(x(tiles) * y(tiles));
    }

    Size2 ImageTiles::startOf(const int tile) const noexcept
    {
        const auto index = static_cast<Size2::ValueType>(tile);
        return Size2((index % x(tiles)) * tileSize, (index / x(tiles)) * tileSize);
    }

    Size2 ImageTiles::extentOf(const Size2& start) const noexcept
    {
        return min(Size2(tileSize), resolution - start);
    }

    int ImageTiles::spiralTile(const int position) const noexcept
    {
        return spiral[static_cast<size_t>(position)];
    }
}
