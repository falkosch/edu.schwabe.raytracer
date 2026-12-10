#pragma once

#include "../EnvironmentSampler.h"
#include "../SceneShader.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // A background that lights the scene as a light: the radiance towards a direction (sample) and a sampler that
    // picks directions by its brightness (SceneShader::sampleEnvironmentLight), weighed against the diffuse and
    // glossy rays. The sampler lies in the background's own frame, which an orientation turns into the world's, and
    // doesn't depend on the brightness, a factor of the radiance: backgrounds that differ in these two alone share it.
    // An image (EnvironmentShader) or a sky (SkyShader).
    class EnvironmentLight : public Shader<SceneShader, BackgroundQuery, spectral::Spectrum>
    {
        // the frame's axes in the world (the matrix's columns), and whether they aren't the world's
        MFloat4x4 orientation;
        bool turned;
        Float brightness;
        std::shared_ptr<const EnvironmentSampler> directions;

    protected:
        // orientation: the frame's axes in the world (a rotation, its columns the axes); brightness: the factor of
        // the radiance. The derived background gives the sampler (setDirections) once it can say its brightness.
        EnvironmentLight(const MFloat4x4& orientation, Float brightness) noexcept;

        void setDirections(std::shared_ptr<const EnvironmentSampler> sampler) noexcept;

        [[nodiscard]] const std::shared_ptr<const EnvironmentSampler>& getDirections() const noexcept;

        // A world direction in the frame
        [[nodiscard]] Float4 toFrame(const Float4& direction) const noexcept;
        [[nodiscard]] Float3x8 toFrame(const Float3x8& directionsIn) const noexcept;

        [[nodiscard]] Float getBrightness() const noexcept;

    public:
        ~EnvironmentLight() override;

        // Whether it is black (nothing to sample)
        [[nodiscard]] bool black() const noexcept;

        // The directions of 8 samples by the brightness for xi in [0, 1)^2, one per lane, and their densities per
        // solid angle
        [[nodiscard]] Float3x8 sampleDirections(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The densities per solid angle of 8 unit directions, and of one
        [[nodiscard]] Float8 density(const Float3x8& directionsIn) const noexcept;
        [[nodiscard]] Float density(const Float4& direction) const noexcept;

        // The luminance of the irradiance on a surface facing the unit direction, without shadows (pi times what a
        // white surface there reflects)
        [[nodiscard]] Float irradiance(const Float4& normal) const noexcept;
    };
}
