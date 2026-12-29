#pragma once

#include "../SceneShader.h"
#include "../sky/Heavens.h"

namespace raytracer
{
    using namespace vectorization;

    // A background without air, all around: the stars, moons and planets of space or of a moon's sky, else black. It
    // isn't a light: diffuse and glossy rays gather the stars' glow, which hardly lights anything, and no shadow ray
    // looks for it. As a light it is wrapped in a ColorEnvironmentShader. Its suns and moons light as directional
    // lights (sky::lightWithoutAir)
    class SpaceShader final : public SceneShader::BackgroundShader
    {
        sky::Heavens heavens;

    public:
        explicit SpaceShader(sky::Heavens heavens) noexcept;

        ~SpaceShader() override;

        [[nodiscard]] const sky::Heavens& getHeavens() const noexcept;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The stars are spread over the ray's footprint, as an image is filtered over it
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;

        // A moon before a sun hides its disc
        [[nodiscard]] Float passesDiscs(const BackgroundQuery& query, Float distance) const noexcept override;
    };
}
