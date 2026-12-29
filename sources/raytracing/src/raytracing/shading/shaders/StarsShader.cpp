#include "raytracing/shading/shaders/StarsShader.h"
#include "../../../stdafx.h"

namespace raytracer
{
    StarsShader::StarsShader(sky::PlacedStars starsIn) noexcept : stars(std::move(starsIn)) {}

    StarsShader::~StarsShader() = default;

    const sky::PlacedStars& StarsShader::getStars() const noexcept
    {
        return stars;
    }

    spectral::Spectrum StarsShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        return spectral::Spectrum{stars.radiance(query)};
    }

    bool StarsShader::samplesImage() const noexcept
    {
        return true;
    }

    bool StarsShader::showsPoints() const noexcept
    {
        return true;
    }
}
