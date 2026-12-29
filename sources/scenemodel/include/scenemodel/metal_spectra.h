#pragma once

#include "SpectrumTable.h"

#include <raytracing/shading/spectral/metal.h>

#include <memory>

namespace scenemodel
{
    // A measured metal's Fresnel reflectance by the exact equations of its index (raytracer::spectral::metalIOR,
    // metalReflectances), every 5 nm from 380 to 780 nm, each built once and shared by every material of the metal:
    // along the normal (F0, its specular channel) and at F82-tint's edge (raytracer::brdf::SpecularFresnel::EdgeCosine)
    [[nodiscard]] std::shared_ptr<const SpectrumTable> metalReflectance(raytracer::spectral::Metal metal);
    [[nodiscard]] std::shared_ptr<const SpectrumTable> metalEdgeReflectance(raytracer::spectral::Metal metal);

    // The same to the sensors, which look beyond the visible: every 10 nm from 300 to 1100 nm
    // (raytracer::spectral::metalReflectancesBeyond)
    [[nodiscard]] std::shared_ptr<const SpectrumTable> metalReflectanceBeyond(raytracer::spectral::Metal metal);
    [[nodiscard]] std::shared_ptr<const SpectrumTable> metalEdgeReflectanceBeyond(raytracer::spectral::Metal metal);
}
