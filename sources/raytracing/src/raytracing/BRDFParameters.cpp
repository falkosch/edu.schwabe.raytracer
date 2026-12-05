#include "raytracing/BRDFParameters.h"
#include "../stdafx.h"

namespace raytracer {
  BRDFParameters::BRDFParameters() noexcept
      : diffuseCoupling(One<spectral::SpectralVector>()), viewDistance() {
  }
}
