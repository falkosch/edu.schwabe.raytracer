#include "raytracing/BRDFParameters.h"
#include "../stdafx.h"

namespace raytracer {
  BRDFParameters::BRDFParameters() noexcept
      : intersection(), surface(), lighting(), fresnel(), reflectanceCoefficient(),
        diffuseCoupling(One<spectral::SpectralVector>()), fractionTransmitted(), transmissionDirection(),
        viewDistance() {
  }
}
