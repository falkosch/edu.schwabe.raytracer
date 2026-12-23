#pragma once

#include <string>
#include <vector>

namespace raytracer
{
  // Reads a JPEG file as 24-bit BGR, the layout of Bitmap: the bottom row first, each row padded to a multiple of 4
  // bytes.
  [[nodiscard]] bool loadJPEG(const std::string& filename, int& width, int& height, std::vector<unsigned char>& bgrData);
}
