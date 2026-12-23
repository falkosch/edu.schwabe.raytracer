#include "raytracing/common/load_jpeg.h"

#include "raytracing/common/load_coded_image.h"

namespace raytracer
{
  bool loadJPEG(const std::string& filename, int& width, int& height, std::vector<unsigned char>& bgrData)
  {
    return loadCodedImage(filename, "JPEG", width, height, bgrData);
  }
}
