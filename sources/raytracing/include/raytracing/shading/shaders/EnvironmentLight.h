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
    // An image (EnvironmentShader), a sky (SkyShader) or one colour (ColorEnvironmentShader).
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

        // Whether a few of its directions hold a good share of its light (a sun in an image: the sampler's peaks),
        // and that share. A light then takes that share of its samples from them and the others from the rest, each
        // with the densities of all (density), and may light by the peaks' irradiance times the lit fraction.
        // peaks: the samples' peaks (whole numbers).
        [[nodiscard]] bool hasPeaks() const noexcept;
        [[nodiscard]] Float peakShare() const noexcept;
        [[nodiscard]] Float3x8
        samplePeakDirections(const Float8& xiX, const Float8& xiY, Float8& densities, Float8& peaks) const noexcept;
        [[nodiscard]] Float3x8
        sampleRestDirections(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The luminance of the peaks' irradiance on a surface with the unit shading normal, seen from the side of the
        // unit surface normal, without shadows, and each peak's cosine there (0 for those it doesn't see)
        Float peakIrradiance(
            const Float4& normal, const Float4& surfaceNormal, EnvironmentSampler::PeakValues& cosines
        ) const noexcept;

        // The densities per solid angle of 8 unit directions, and of one
        [[nodiscard]] Float8 density(const Float3x8& directionsIn) const noexcept;
        [[nodiscard]] Float density(const Float4& direction) const noexcept;

        // The densities of 8 unit directions, 0 where they lie among the peaks: those of sampleRestDirections, for
        // directions that weren't sampled by it
        [[nodiscard]] Float8 restDensity(const Float3x8& directionsIn) const noexcept;

        // The luminance of the irradiance on a surface facing the unit direction, without shadows (pi times what a
        // white surface there reflects)
        [[nodiscard]] Float irradiance(const Float4& normal) const noexcept;

        // The linear sRGB of its radiance averaged over all directions, a sky's with its sun: the ambient light that
        // follows it (the light everywhere, without what surfaces hide)
        [[nodiscard]] virtual Float4 meanRGB() const noexcept = 0;
    };
}
