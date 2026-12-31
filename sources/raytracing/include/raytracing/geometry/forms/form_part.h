#pragma once

#include "Form.h"
#include "meshes/Mesh.h"

#include <vectorization.h>

#include <map>
#include <memory>
#include <utility>

namespace raytracer
{
    using namespace vectorization;

    // The parts of forms that were built already, by the form and the material: for many objects of one form. They hold
    // as long as the forms do
    using FormParts = std::map<std::pair<const Form*, UInt_32>, std::shared_ptr<const Mesh>>;

    // The part of a form's surface whose hits name one of its materials (FacetIntersection::material), as a mesh of its
    // own in the form's space: a mesh's facets, a CSG form's by the facets that stand for its surface (formFacets).
    // Null where nothing of it names the material and for the forms without facets. parts: gets it, and has it for
    // the next object
    [[nodiscard]] std::shared_ptr<const Mesh> formPart(const Form& form, UInt_32 material, FormParts& parts);
}
