#pragma once

#include "AmbientLightModel.h"
#include "LightModel.h"

#include <raytracing/shading/LightInfo.h>

namespace scenemodel
{
    using namespace vectorization;

    // The colour in linear sRGB at luminance 1: what a light's brightness scales. Zero for a colour without luminance
    // (black).
    Vector3 unitLuminanceColor(const Color& color);

    // The area of a box light's emitting faces (LightModel::faceBit) at the full size
    Float emittingArea(const Vector3& size, UInt_32 emittingFaces);

    // The luminance the raytracer's light emits for the model's brightness (LightModel): the intensity of a point or
    // sphere light (pi times the brightness), the radiance of a box light's faces (pi times the brightness times 4 over
    // their area: the light of a point light spread over them), the irradiance of a directional light (pi times the
    // brightness)
    Float emittedLuminance(const LightModel& light);

    // The raytracer's light: placement and emittance; spectral colours keep their spectrum (EmitterKind), the others
    // emit linear sRGB
    raytracer::LightInfo compileLight(const LightModel& light);

    // The radiance (linear sRGB, w 0) the glowing object of a sphere or box light shows; zero for other lights
    Float4 emitterRadiance(const LightModel& light);

    // The radiance (linear sRGB, w 0) of the ambient light
    Float4 ambientRadiance(const AmbientLightModel& ambient);
}
