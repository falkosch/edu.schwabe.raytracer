#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  struct Tools {
    [[nodiscard]] static UInt_64 seed() noexcept;
  };
}
