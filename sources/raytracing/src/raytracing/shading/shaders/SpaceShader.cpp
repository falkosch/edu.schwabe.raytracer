#include "raytracing/shading/shaders/SpaceShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    SpaceShader::SpaceShader(sky::Heavens heavensIn) noexcept : heavens(std::move(heavensIn)) {}

    SpaceShader::~SpaceShader() = default;

    const sky::Heavens& SpaceShader::getHeavens() const noexcept
    {
        return heavens;
    }

    spectral::Spectrum SpaceShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        return spectral::Spectrum{heavens.radiance(query)};
    }

    bool SpaceShader::samplesImage() const noexcept
    {
        return true;
    }

    bool SpaceShader::showsPoints() const noexcept
    {
        return true;
    }

    Float SpaceShader::passesDiscs(const BackgroundQuery& query, const Float distance) const noexcept
    {
        return heavens.passes(query.direction, query.spread, distance);
    }
}
