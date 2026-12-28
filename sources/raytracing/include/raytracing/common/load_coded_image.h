#pragma once

#include <span>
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

  // The same of an image file's bytes, a PNG's or a JPEG's by its content, as another file holds them (a glTF file);
  // name: what the log calls it
  [[nodiscard]] bool decodeCodedImage(
    std::span<const unsigned char> file, const std::string& name, int& width, int& height,
    std::vector<unsigned char>& bgrData, bool withAlpha = false
  );
}
