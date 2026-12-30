#pragma once

#include "Intersectable.h"

#include <primitives.h>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  // coords at facet intersections
  struct FacetIntersection {
    // point of intersection in model space
    Float4 msVertex;

    // surface normal at intersection in model space
    Float4 msSurfaceNormal;

    // point of intersection
    Float4 vertex;

    // surface normal at intersection
    Float4 surfaceNormal;

    // smoothed normal at intersection
    Float4 smoothedNormal;

    // texture coords at intersection
    Float4 texCoords;

    // The footprint of the ray there in texture coordinates, two diameters of an ellipse as HDRImage::sampleFiltered
    // takes them (RayCone::footprint): Raytracer::trace sets it where the material samples images. 0 (the default) is
    // the point alone
    Float4 textureFootprint;

    // The diameter of what the ray stands for on the surface there (lengths of the scene), for what is finer than that:
    // noise fades to its mean. Raytracer::trace sets it where the material takes it (Shader::takesWidth). 0 (the
    // default) is the point alone
    Float width;

    // node of the facet
    const Intersectable<RayCast, FacetIntersection> *node;

    // The material of the hit among its object's: 0 its own, i > 0 the i-th of its operand materials
    // (ObjectShader::setOperandMaterials), as the CSG operand the hit lies on names it (the innermost one that names
    // one); SceneObject sets 0 before its form looks
    UInt_32 material;

    // How much of the ray's width the surface covers there (hasWidth(RayCast)): below 1 only at a cutout
    // (Mesh::setCutout) hit by a ray with a width, which goes on behind it with the rest; SceneObject sets 1 before
    // its form looks
    Float coverage;

    FacetIntersection() noexcept;
  };
}
