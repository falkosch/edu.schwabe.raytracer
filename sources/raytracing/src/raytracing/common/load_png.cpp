#include "raytracing/common/load_png.h"

#include "raytracing/common/load_coded_image.h"

namespace raytracer
{
  bool loadPNG(const std::string& filename, int& width, int& height, std::vector<unsigned char>& bgrData)
  {
    return loadCodedImage(filename, "PNG", width, height, bgrData);
  }
}
