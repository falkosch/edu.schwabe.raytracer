#pragma once

#include <string>

namespace raytracer
{
  [[nodiscard]] bool
  savePNG(const std::string& filename, int width, int height, int stride, const unsigned char* bgrData);
}
