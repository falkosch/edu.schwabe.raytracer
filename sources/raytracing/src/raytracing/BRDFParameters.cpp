#include "raytracing/BRDFParameters.h"
#include "../stdafx.h"

namespace raytracer {
  BRDFParameters::BRDFParameters() noexcept
      : intersection(), surface(), lighting(), transmissionDirection(), fresnel(), reflectanceCoefficient(),
        diffuseCoupling(One<spectral::SpectralVector>()), fractionTransmitted(), viewDistance() {
  }
}
