#pragma once

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/shading/ObjectShader.h>
#include <vectorization.h>

#include <memory>
#include <vector>

namespace scenemodel
{
    // A kind of plant as the scene has it: its forms, which the plants borrow, one per variant, what its plants' shaders
    // sample without owning it, the indices of the colour spectra that their materials hold, and how many there are
    struct CompiledPlantKind
    {
        std::vector<std::shared_ptr<const raytracer::Form>> forms;
        std::vector<std::unique_ptr<const raytracer::ObjectShader::MaterialShader>> shaders;
        std::vector<vectorization::UInt_32> spectra;
        vectorization::ASizeT count{};
    };
}
