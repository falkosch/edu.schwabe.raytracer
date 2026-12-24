#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
  // Reads an image file that the Windows Imaging Component decodes, if it is of the format ("PNG" or "JPEG"), as
  // 24-bit BGR, the layout of Bitmap: the bottom row first, each row padded to a multiple of 4 bytes. An alpha channel
  // is dropped; withAlpha, the image is 32-bit BGRA instead, the alpha as the file has it (not multiplied into the
  // colours; 255 where the file has none), the rows without padding.
  [[nodiscard]] bool loadCodedImage(
    const std::string& filename, std::string_view format, int& width, int& height, std::vector<unsigned char>& bgrData,
    bool withAlpha = false
  );
}
