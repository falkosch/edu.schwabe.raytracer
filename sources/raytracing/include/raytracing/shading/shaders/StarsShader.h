#pragma once

#include "../SceneShader.h"
#include "../sky/PlacedStars.h"

namespace raytracer
{
    using namespace vectorization;

    // A background of stars without air, all around: the sky in space or on a moon. It isn't a light: diffuse and
    // glossy rays gather its glow, which hardly lights anything, and no shadow ray looks for it. As a light it is
    // wrapped in a ColorEnvironmentShader
    class StarsShader final : public SceneShader::BackgroundShader
    {
        sky::PlacedStars stars;

    public:
        explicit StarsShader(sky::PlacedStars stars) noexcept;

        ~StarsShader() override;

        [[nodiscard]] const sky::PlacedStars& getStars() const noexcept;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The stars are spread over the ray's footprint, as an image is filtered over it
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;
    };
}
