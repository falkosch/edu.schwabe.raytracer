#pragma once

#include "AmbientLightModel.h"
#include "LightModel.h"

#include <raytracing/shading/LightInfo.h>

namespace scenemodel
{
    using namespace vectorization;

    // The colour in linear sRGB at luminance 1: what a light's brightness scales. Zero for a colour without luminance
    // (black).
    Float3 unitLuminanceColor(const Color& color);

    // The area of a box light's emitting faces (LightModel::faceBit) at the full size
    Float emittingArea(const Float3& size, UInt_32 emittingFaces);

    // The luminance the raytracer's light emits for the model's brightness (LightModel): the intensity of a point or
    // sphere light (pi times the brightness), the radiance of a box light's faces (pi times the brightness times 4 over
    // their area: the light of a point light spread over them), the irradiance of a directional light (pi times the
    // brightness), the radiance of a spot light's emitter (pi times the brightness over its area: its intensity along
    // the axis that of a point light) or a point emitter's intensity along the axis (pi times the brightness)
    Float emittedLuminance(const LightModel& light);

    // The raytracer's luminaire of a spot light: its axis towards the target (down without one), its sides u level
    // with the horizon (up x axis; -x for a spot aimed straight up or down) and v = axis x u, rolled about the axis,
    // the emitter's and the shutter's half sizes, the length, the honeycomb's slope
    raytracer::SpotLightGeometry compileSpot(const LightModel& light);

    // How bright a spot light lights a white surface facing it on its axis at the distance 1 from the shutter, in the
    // units of its brightness: the part of the emitter seen through the shutter there and the honeycomb's transmission
    Float spotAxisBrightness(const LightModel& light);

    // The raytracer's light: placement and emittance; spectral colours keep their spectrum (EmitterKind), the others
    // emit linear sRGB
    raytracer::LightInfo compileLight(const LightModel& light);

    // The radiance (linear sRGB, w 0) the glowing object of a sphere or box light shows; zero for other lights
    Float4 emitterRadiance(const LightModel& light);

    // The radiance (linear sRGB, w 0) of the ambient light
    Float4 ambientRadiance(const AmbientLightModel& ambient);
}
