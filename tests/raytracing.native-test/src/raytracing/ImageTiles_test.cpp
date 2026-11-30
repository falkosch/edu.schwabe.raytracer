#include "raytracing_tests.h"

#include <raytracing/ImageTiles.h>

#include <vector>

namespace raytracer::test {
  TEST_CLASS(ImageTilesTest) {
    // How often the tiles cover each pixel of the image
    static std::vector<int> coverage(const Size2 &resolution, const ImageTiles &tiles) {
      auto covered = std::vector<int>(x(resolution) * y(resolution));
      for (auto tile = 0; tile < tiles.count(); ++tile) {
        const auto start = tiles.startOf(tile);
        const auto extent = tiles.extentOf(start);
        for (auto row = Zero<ASizeT>(); row < y(extent); ++row) {
          for (auto column = Zero<ASizeT>(); column < x(extent); ++column) {
            covered[x(start) + column + (y(start) + row) * x(resolution)] += 1;
          }
        }
      }
      return covered;
    }

    static void assertCoveredOnce(const Size2 &resolution, const ASizeT tileSize) {
      for (const auto count : coverage(resolution, ImageTiles(resolution, tileSize))) {
        Assert::AreEqual(1, count, L"every pixel in exactly one tile", LINE_INFO());
      }
    }

    static void assertSize(const ASizeT width, const ASizeT height, const Size2 &size, const wchar_t *message) {
      Assert::AreEqual(width, x(size), message, LINE_INFO());
      Assert::AreEqual(height, y(size), message, LINE_INFO());
    }

  public:
    TEST_METHOD(tilesDivideTheImageEvenly) {
      const auto tiles = ImageTiles(Size2(512, 512), 8);
      Assert::AreEqual(64 * 64, tiles.count(), L"count", LINE_INFO());
      assertSize(0, 0, tiles.startOf(0), L"first tile");
      assertSize(8, 0, tiles.startOf(1), L"second tile");
      assertSize(0, 8, tiles.startOf(64), L"second row");
      assertSize(8, 8, tiles.extentOf(tiles.startOf(64 * 64 - 1)), L"last tile");
    }

    TEST_METHOD(lastTilesEndAtTheImagesBorder) {
      // 20 x 10 pixels in tiles of 8: 3 x 2 tiles, the last column 4 wide, the last row 2 high
      const auto tiles = ImageTiles(Size2(20, 10), 8);
      Assert::AreEqual(6, tiles.count(), L"count", LINE_INFO());
      assertSize(16, 0, tiles.startOf(2), L"last column");
      assertSize(4, 8, tiles.extentOf(tiles.startOf(2)), L"last column's extent");
      assertSize(16, 8, tiles.startOf(5), L"last tile");
      assertSize(4, 2, tiles.extentOf(tiles.startOf(5)), L"last tile's extent");
    }

    TEST_METHOD(everyPixelIsInExactlyOneTile) {
      assertCoveredOnce(Size2(20, 10), 8);
      assertCoveredOnce(Size2(64, 64), 16);
      assertCoveredOnce(Size2(7, 13), 5);
      assertCoveredOnce(Size2(5, 3), 128);
    }

    TEST_METHOD(spiralStartsAtTheCenterAndTakesEveryTileOnce) {
      // 5 x 3 tiles: the center tile is column 2 of row 1, then right, down, left, left, up, up, ...
      const auto tiles = ImageTiles(Size2(40, 24), 8);
      Assert::AreEqual(15, tiles.count(), L"count", LINE_INFO());
      const int expected[] = {7, 8, 13, 12, 11, 6, 1, 2, 3, 4, 9, 14, 10, 5, 0};
      for (auto position = 0; position < 15; ++position) {
        Assert::AreEqual(expected[position], tiles.spiralTile(position), L"spiral", LINE_INFO());
      }
    }

    TEST_METHOD(spiralTakesEveryTileOfAnyGridOnce) {
      for (const auto &resolution : {Size2(512, 512), Size2(20, 10), Size2(8, 200), Size2(200, 8), Size2(1, 1)}) {
        const auto tiles = ImageTiles(resolution, 8);
        auto taken = std::vector<int>(static_cast<size_t>(tiles.count()));
        for (auto position = 0; position < tiles.count(); ++position) {
          taken[static_cast<size_t>(tiles.spiralTile(position))] += 1;
        }
        for (const auto count : taken) {
          Assert::AreEqual(1, count, L"every tile once", LINE_INFO());
        }
      }
    }

    TEST_METHOD(tileSizeIsAtLeastOnePixel) {
      const auto tiles = ImageTiles(Size2(4, 3), 0);
      Assert::AreEqual(12, tiles.count(), L"a tile per pixel", LINE_INFO());
      assertSize(1, 1, tiles.extentOf(tiles.startOf(11)), L"extent");
      assertCoveredOnce(Size2(4, 3), 0);
    }
  };
}
